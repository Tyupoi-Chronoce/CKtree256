# Tree256 缓存与后台淘汰线程：当前实现与边界

> 状态：**已实现**；本文描述 2026-12-23 main 工作树的实际代码，不是未来设计稿。
> 基准源码：`classBasic.cpp` 1106 行，SHA256 `b7965cb8cfc575746e8995b365e03c024eacdf7876370f558fd9d3e9344d051f`。
> 源码或行号变化后重读。实现前提仍然是 pre-alpha：普通调用路径有临时探针，但没有 TSAN/ASan，也没有正式并发压力套件。

## 1. 已有组件

- `privateMutex`（`std::mutex`，非递归）保护树结构、外部链接记录、HVcache 三块数组、命中统计和 worker 状态。**public** 方法每入口取一次；**private helper** 要求调用方已持锁，自己不再锁。`_find_node` 仍用 `tempNodeP_4easyFind` 这个成员做临时 scratch。
- HVcache 的有效槽是 `1..size0f_HVcache`（`size = max(255, HVcache_size)`）；`HVcache_nodeP[0]` 是哨兵。`HVcache_nodeP` 持有 **非拥有** 的 `treeNode*`，`HVcache_aliveState` 和 `HVcache_generation` 与它等长。缓存不拥有也不删除节点；节点由树拥有。
- `speedUp_with_HVcacheStack` 打开时用 `_stack<size_t> HVcache_freeSlots_stack`（节点池栈）保存空闲索引。
- `_get_linkNode` 在解析跨分支链接时先查源节点记录的缓存；校验失败就清源记录、回退按路径解析。`_put2cache` 在目标命中达到阈值时尝试把**目标**放入缓存，并在**源节点**的 `is_linkNode_targetCached / linkNode_cacheIndex / linkNode_cacheGeneration` 上记录快地址。路径仍然是事实来源。
- `_cache_eviction` 是内部同步淘汰例程。`auto_cache_eviction == true` 的实例在构造时启动一个 `std::thread` 运行 `_thread_loop`；默认关闭。`auto_cache_eviction` 为真时 public `cache_eviction` 直接返回 `false`，手动和自动不混用。

## 2. 生命周期

### 构造（`classBasic.cpp:817-874`）

1. `size0f_HVcache` 取 `max(HVcache_minSize, HVcache_size)`（最小值 `0xff`）。成员初始化器先设置选项和标志。
2. 先用四个 `unique_ptr` 独立持有 root node、`treeNode*[]`、`bool[] alive`、`uint32_t[] generation`；全部成功后再把裸成员指向它们。
3. `treeID` 从 `_tree_IDG`（`std::atomic<size_t>`，`fetch_add`）取得。
4. 若开 `speedUp`，从最大索引倒序把空格 push 进 free-slots 栈。
5. **最后**才在 `if (auto_cache_eviction)` 里的 `try` 中构造 `back_thread = std::thread(&Tree256::_thread_loop, this)`。
6. 如果线程构造抛异常，`catch (... )` 将四个裸成员指针置空再 `throw`，让仍在作用域的 `unique_ptr` 释放所有已分配内存。没有成功构造的 Tree256 不运行析构，所以不能只依赖析构清内存。
7. 成功后才对四个 `unique_ptr` `release()`，再按调试开关打印。worker 此时已启动；线程可能立刻阻塞在 `privateMutex` 上。所有它要读的成员在线程启动前已经初始化。
8. `Tree256` 复制构造和复制赋值都 `= delete`；没有实现移动。扩展这个类时不要把数组释放/线程启动顺序打乱。

### 析构（`classBasic.cpp:1078-1097`）

1. 取 `privateMutex`，在锁内设 `backThread_stopRepuested = true`，然后释放锁。
2. 锁外 `backThread_CV.notify_all()`；若 `back_thread.joinable()` 就在**未持有 `privateMutex`** 时 `join()`。
3. join 返回后重新取锁，`_free_nodeTree(&rootNodeP)`，再 `delete[]` 三个数组（`HVcache_nodeP`、`HVcache_aliveState`、`HVcache_generation`）。
4. 顺序不能反：worker 循环在 `wait_for` 醒来并返回时持有 `privateMutex`。如果析构先拿锁再 join 会死锁。若没有开启 auto，`back_thread` 是默认构造的；`joinable()` 为 false，直接略过 join。

`stop` 请求和 `evictionRequested` 是锁保护的普通 bool，不是 atomic；只有 `_tree_IDG` 是 atomic。`notify_all` 可以发生在释放锁后——谓词和锁保证不会丢唤醒。

## 3. worker 循环（`_thread_loop`，`classBasic.cpp:764-812`）

`_thread_loop` 是 `noexcept`，函数体包在 `try` 中。正常全程持有 `std::unique_lock<std::mutex> lock(privateMutex)`；`wait_for` 会临时放锁并在返回时重新持有。

- 初始 `uint16_t wait_time_unitSec = 16`；`cache_usedSlots_checkPoint = cache_usedSlots`；`running_times = 0`；`last_time = steady_clock::now()`。
- 每轮 `backThread_CV.wait_for(lock, seconds(wait_time_unitSec), predicate)`，谓词是 `backThread_evictionRequested || backThread_stopRepuested`。因此，没有请求也没有停止时按当前秒数超时醒来；有请求/停止可提前唤醒。
- 醒来后：`usedSlots_delta = max(0, cache_usedSlots - checkpoint)`；`waitet_time_unitSec = duration_cast<double>(now - last_time).count()`；更新 `last_time = now`；`usedSlots_speed = elapsed > 0 ? delta / elapsed : 0`；`cache_used_rate = cache_usedSlots / size0f_HVcache`。
- `need_eviction = backThread_evictionRequested || cache_used_rate > 0.86`。
- 下一轮等待时间按占用率或增速选（按此顺序）：`rate > 0.75 || speed > 8` 取 `8` 秒；否则 `rate > 0.5 || speed > 3` → `16`；否则 `rate > 0.3 || speed > 1.5` → `32`；否则 `128` 秒。这些是硬编码启发式，未做调参结论。
- 若 `backThread_stopRepuested` 则 `break`。否则清 `backThread_evictionRequested = false`，调用 `_thread_run_aCycle(running_times, need_eviction)`，`++running_times`，更新 checkpoint，循环。注意 `need_eviction` 是醒来时从当前 `cache_usedSlots` 再算的；占用率阈值本身不会立即唤醒，只有 `wait_for` 到期或 `evictionRequested` 被 notify 才会检查。入缓存失败设请求正是为了提前唤醒。
- 异常处理：任何异常离开 `try` 时 unique_lock 先析构释放锁，然后 `catch (... )` 重新取锁并置 `backThread_failed = true`；线程正常结束（不是 unwind）。若手动无锁调用内层 helper 抛异常会不同，不要那样调用。
- `get_backThread_alive()` 返回 `auto_cache_eviction ? !backThread_failed : false`（`:1068`）。它是状态标志，不做 OS 线程探测；自动模式已开启且 worker 没进 catch 时返回 true。`backThread_failed` 当前没有对外细分原因。

### 周期动作（`_thread_run_aCycle`，`:742-756`）

- 若 `need_eviction`：`_cache_eviction(true, true)`，即 sweep + hit_downGrade，penalty 用默认参数 `8u`，返回。
- 否则依 `running_times`：
  - `% 5 == 0`：`sweep = true`，penalty 保持 `4u`；
  - 否则 `% 7 == 0`：`sweep = true`，`penalty = 8u`；
  - 否则 `% 3 == 0`：`hit_downGrade = true`，`sweep = false`，penalty `4u`；
  - 其他：本轮不做操作。
- 最后调 `_cache_eviction(sweep, hit_downGrade, penalty_value)`。因为分支是 `else if`，35 的倍数走 `%5` 的分支而不是 `%7`。

## 4. 缓存准入与淘汰

### 4.1 准入

`_get_linkNode`（`classBasic.cpp:670-734`）解析外部链接：

- 源记录声称目标在缓存时，要求 `linkNode_cacheIndex` 在有效范围，`HVcache_aliveState[index]` 为真、`HVcache_nodeP[index]` 非空、槽 `HVcache_generation` 等于源记录 generation，且目标 `self_in_cache && self_cacheIndex == index`。全部满足才算 cache hit，递增目标的 `hitCounts_4beJumped` 及 `cacheHit_timesCount`、`linkJump_timesCount`；饱和到最大值后不再加。任何校验失败走 `_forget_link_cache` 再按路径解析。
- 路径命中目标后递增目标 `hitCounts_4beJumped`（饱和），当它 **严格大于** `minCounts_move2cache = 0x0f (15)` 才调 `_put2cache`；同时递增 `linkJump_timesCount`。目标路径长度为 0 的根节点特判：只累计计数并返回 root，不进入缓存（不能把 root 放入 HVcache）。
- `_put2cache`（`:537-573`）：必须已有外部链接且目标可解析；目标命中数 `<= 15` 时返回 false。若源记录的旧槽仍指向这个目标，则刷新记录并返回 false（已在缓存）；否则清源记录。随后 `_can_putInto_cache(targetNodeP)`。成功“新放入”才返回 true，并写源记录 `is_linkNode_targetCached = true / linkNode_cacheIndex / linkNode_cacheGeneration`。
- `_can_putInto_cache`（`:144-235`）只在锁内运行：`speedUp` 时可先从 self 标志和 free stack 取空槽，失败再线性扫描找已有或在用的槽；普通路径扫 `1..size`，遇 `!alive` 的可作空槽。有槽则写 `HVcache_nodeP[slot] = node`、alive=true、`generation = _nextCacheGeneration(gen)`、新增时 `++cache_usedSlots`、设 node `self_in_cache=true / self_cacheIndex`。若没有空槽且 auto 开：`++cache_admissionFailures`、设 `backThread_evictionRequested = true`、`backThread_CV.notify_one()`。没有自动线程时不通知，不会自动淘汰。
- 链接替换、被释放的节点、校验失败的旧缓存记录走 `_forget_link_cache` / `_remove_self_from_cache`。清槽增 generation、减 `cache_usedSlots`，可 push 回 free-slots 栈。**没有 pin**；缓存只存快捷指针，不保节点生存期。

### 4.2 `_cache_eviction(sweep, hit_downGrade, penalty)`（`:361-438`）

一次 O(size) 锁内扫描，`1..size`；不是 LRU，也不算命中率淘汰。含义：

1. `!alive` 但指针非空：指针置 nullptr，generation 递增（`_nextCacheGeneration`，保证非 0），speedUp 且未在栈中则 push 该索引；`isFull=false`，跳过该槽。**不调整 cache_usedSlots**。
2. `alive` 但指针空：alive 置 false、generation 递增、可选 push；`isFull=false`，跳过。**同样不调整 cache_usedSlots**。
3. 对有效槽：若 `hit_downGrade`，先做 `hitCounts_4beJumped *= 0.8`（uint32 整数截断，即降约 20%）。若 `sweep` 且更新后的 counts `<= minCounts_move2cache (15)`，调 `_remove_self_from_cache(node)`；成功则计数再减 `penalty`（若原本 `<= penalty` 则置 0），`result = true`，继续。
4. 没被 sweep 的槽参与 `leastNode` / `leastCount` 选择，保存当前扫描中 hits 最小的有效节点（平手保留先遇到的）。
5. 扫描结束：如果 `isFull && !result && leastNode != nullptr`，即没发现任何空槽、本轮 sweep 没逐出一项，则兜底逐出 `leastNode`，同样扣 penalty、`result = true`。如果有空槽则 `isFull` 已被前面设 false，不强行逐出。
6. 返回 true 表示至少逐出一项（包括兜底）；否则 false。`evictedNodes_counts` 只是调试打印用。`_remove_self_from_cache` 返回 false 时当前实现可能提前 `return false`；锁状态不变。

`cache_usedSlots` 是由增量维护的计数；上面第 1、2 类 broken-slot 修复不会修正它。因此在异常状态恢复后，占用率、`_print_general_debugInfo` 的统计可能与真实槽数有差。这是已知遗留，不要在文档或测试里假定二者始终一致。

### 4.3 统计

- `cacheHit_timesCount / linkJump_timesCount` 在锁内更新并在 `UINT64_MAX` 饱和；`hitCounts_4beJumped` 在 `UINT32_MAX` 饱和。
- `get_cacheHit_rate()` 在 `linkJump_timesCount == 0` 时返回 `0.0`，否则 `cacheHit_timesCount / linkJump_timesCount`（double）；空树是 0，不是 NaN。
- `cache_admissionFailures` 和 `cache_underPressure` 是内部字段，没有 public getter；`cache_underPressure` 当前未见读写。调试打印会读状态，不能当作并发安全接口。

## 5. 锁、异常和外部 C API 的边界

- private helper（`_cache_eviction`、`_thread_run_aCycle`、`_thread_loop`、`_can_putInto_cache`、`_put2cache`、`_remove_self_from_cache`、`_free_nodeTree` 等）要求调用方持 `privateMutex`。public 方法用 `unique_lock` 包住整个操作，不要把它们改成内部递归加锁。
- worker 只拿 `privateMutex` 并调已持锁的 private helper；不要在 worker 内调用会再加锁的 public `get_linkNode` / `free_nodeTree`。public 入口也不要持锁等 worker 或 join。
- extC 外观（`lib_extC.cpp`）还多一把进程级 registry mutex：包装函数持它，再调用 Tree256 的 public 方法（Tree256 再拿 `privateMutex`）。此顺序是 registry → privateMutex。`destroy_tree` 把 `unique_ptr<Tree256>` 移出后释放 registry 锁，再在锁外析构，从而等 worker join。不要把 registry 锁传进 worker 或让 worker 回拿它。
- 返回值失效规则：`get_linkNode` 返回树内裸 `treeNode*`，函数返回时已释放锁；缓存淘汰只清快捷表，不删节点，所以单看淘汰不会让它悬垂。但另一线程或之后的 `free_nodeTree` / 析构会删除节点，指针立即悬垂。没有 pin、引用计数或稳定节点句柄；并发 free 与使用返回值不是受支持的安全用法。`get_linkData` 返回 `dataP`，data 本身始终是用户的非拥有指针，用户负责其生存期。`get_linkNode` 的 extC 包装暂为 C++ only，不导出 C 符号。
- 不要用“临时加个锁”替代生命周期设计：若需要跨线程安全返回节点，应做稳定句柄（索引+generation）或 pin/共管所有权。

## 6. 限制与未验证项

- **每实例最多一个 worker**：无共享线程池/调度器；实例越多线程数线性增长。auto 开启时即使缓存长时间为空也启动线程，初始等待 16 秒。等待时间的 8/16/32/128 秒、0.86/0.75/0.5/0.3 阈值和 1.5/3/8 增速阈值是硬编码，未做系统调参。
- 没有 TSAN、ASan（本机无 libasan），没有正式并发压力套件或 CI。历史上的临时探针覆盖了准入、命中、sweep、降级、auto worker、重复构造析构，不能据此声称任意并发安全。`test/` 是 2026-12-21 的 ignored 历史快照，不是当前证据。
- 缓存淘汰的 broken-slot 修复不维护 `cache_usedSlots`；无 pin，无路径 revision/hash；同路径删后重建可能让旧链接解析新节点。这些是设计层限制，不是靠本文保证已修。
- 时间戳用 libstdc++ 私有 `std::chrono::_V2::steady_clock` 类型，代码/测试不要假定跨标准库 ABI。
- `_thread_loop` 与 `_thread_run_aCycle` 的返回/异常契约是内部事实；`get_backThread_alive` 只反映标志。`std::thread` 构造失败由构造函数重新抛出，调用方必须接住；不会静默降级。
- 析构深层子树仍递归，可能栈溢出；后台淘汰不改变这一点。

## 7. 复现入口

主源当前可用下列 flags 严格编译（本机 w64devkit GCC 14.2.0）：

~~~powershell
g++ -std=c++20 -O2 -Wall -Wextra -Wpedantic -Werror smoke.cpp -o smoke.exe
./smoke.exe
g++ -std=c++20 -O2 -Wall -Wextra -Wpedantic -Werror testMain.cpp -o testMain.exe
./testMain.exe
~~~

`smoke.cpp` 的 target-side 场景覆盖阈值准入、缓存命中、重新 link 和缓存目标释放；`testMain.cpp` 是用户实验入口，带调试输出。C++20/Windows 的常规构建与这些测试不等价于并发正确性证明。文档和源码快照更新时，请同时核对 `_thread_loop` 的实际分支和 `classBasic.cpp` 行号。

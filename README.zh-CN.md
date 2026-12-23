# CKtree256

[English](README.md) · 简体中文

一个实验性的 256 叉字节基数树：用按路径寻址的跨分支链接和树内热路径缓存，把「路径即坐标」做成一个 C++20 原型，并附带一层小型 C ABI 外观。它不是可用于生产的索引。

## 概览

长期设计叫 **PathLink-Graph（PLG）**：每条树边消费路径的一个字节，所以 key 是显式长度的字节序列（0x00 是普通字节），树深等于字节数。节点可以保存一个不拥有所有权的数据指针、一个按需分配的 256 项子节点数组，以及一份以复制字节路径表示的目标链接。链接可以直接解析为节点（`get_linkNode`），也可以连续跳转取终点数据（`get_linkData`）。被频繁命中的目标会进入一个有界的指针缓存，后续路径解析可以走带 generation 校验的缓存快捷路径。

**状态：** pre-alpha。API 和 ABI 仍在变动，请勿用于生产。最近变动见 [version.md](version.md)。本 README 描述 2026-12-23 的源码状态。

## 仓库结构

| 路径 | 用途 |
|---|---|
| [classBasic.cpp](classBasic.cpp) | C++ 实现（`CKtree::Tree256`、`CKtree::treeNode`），树本身的唯一权威源。 |
| [libs/_stack.h.cpp](libs/_stack.h.cpp) | 带节点池的小型指针栈，由 `classBasic.cpp` 包含，用作可选的缓存空闲槽索引栈。 |
| [lib_extC.cpp](lib_extC.cpp) | C ABI 外观：句柄注册表、生命周期函数，以及包装 `Tree256` 的 `result_*` 操作。它包含 `classBasic.cpp`。 |
| [_4lib_work/CKtree256_extC.h](_4lib_work/CKtree256_extC.h) | C 优先的显式实参头文件；C11 与 C++17+，无默认实参和宏。 |
| [_4lib_work/CKtree256_extC.hpp](_4lib_work/CKtree256_extC.hpp) | ABI 相同的 C++ 便利头文件，提供默认实参和初始化宏。两个头不要放进同一个翻译单元。 |
| [_4lib_work/CKtree256_extC.cpp](_4lib_work/CKtree256_extC.cpp) | 由 `classBasic.cpp` + `libs/_stack.h.cpp` + `lib_extC.cpp` 生成的独立快照，用来编译静态库。 |
| [lib/CKtree256_extC.h](lib/CKtree256_extC.h)、[lib/CKtree256_extC.hpp](lib/CKtree256_extC.hpp)、[lib/libCKtree256_extC.a](lib/libCKtree256_extC.a) | 当前头文件副本和预编译静态库（MinGW-w64 x86-64，GCC 14.2.0）。 |
| [docs/C_API_design.md](docs/C_API_design.md) | 已实现的 extC API 及其生命周期规则。 |
| [docs/threading_design_notes.md](docs/threading_design_notes.md) | 已实现的锁、后台线程、缓存准入和淘汰行为，以及边界。 |
| [smoke.cpp](smoke.cpp)、[testMain.cpp](testMain.cpp) | 独立 demo，直接包含 `classBasic.cpp`：smoke 测简短的成功路径，testMain 输出详细调试统计。它们不是完整测试套件。 |
| [version.md](version.md)、[AGENTS.md](AGENTS.md) | 版本变动与项目约定。 |

`test/*.md` 是 2026-12-21 的历史快照记录，被 git 忽略，不是当前源码的测试结果。旧的 `_4lib_work/CKtree256.cpp` + `_4lib_work/CKtree256.hpp` 和 `lib/libCKtree256.a` 是 11 月的旧 C++ 拆分，不含当前 extC 和缓存后台线程 API；不要把它们当作当前库来链接。

## 现在能做什么

- **显式字节路径。** key 是 `(uint8_t* bytes, size_t length)`。`NULL` + 0 长度表示根，`NULL` + 正长度非法。允许内嵌 NUL 和非 ASCII 字节。
- **树与数据。** `createChildren`、`put_data`、`get_data`、`erase_data`、`free_nodeTree`。`put_data` 会补齐缺失的中间节点，并保存非拥有的 `Type*`（即 `void*`）；传入空数据指针被拒绝。再次 `put_data` 覆盖旧指针，不释放旧对象。`erase_data` 只清空指针，不剪枝、不删链接。`get_data` 对「节点不存在」和「节点没存数据」都返回 `nullptr`。
- **路径链接。** `link_node(sourceKey, targetKey)` 要求两端节点都存在，复制一份目标路径，后续调用可替换源节点的链接。`get_linkNode` 返回借用的 `treeNode*` 目标节点。`get_linkData(key, jump_times = 1)` 连续跟随指定次数的链接，返回终点节点的数据（传 0 直接读起点数据）；链接中断或数据为空返回 `nullptr`。链接不会钉住目标：目标被释放后该链接就无法解析。
- **子树释放。** `free_nodeTree` 删除非根子树及其后代，一并清理复制的外部路径和缓存状态；绝不释放数据指针，也拒绝释放根。递归遍历，很深的树可能耗尽调用栈。
- **热路径缓存。** 每个 `Tree256` 有 `max(HVcache_size, HVcache_minSize)` 个槽，`HVcache_minSize == 255`。链接目标的命中计数超过 `minCounts_move2cache`（15）后可望进入缓存。命中时会校验源节点记录、槽 generation 和目标自缓存状态，通过时直接返回缓存目标；过期记录会清除并回退到路径解析。这是实验性的命中计数缓存，不是 LRU。
- **缓存控制。** `cache_eviction(sweep = false, hit_downGrade = false, penalty_value = 8u)` 可先把所有命中计数乘 0.8（降 20%），在 sweep 时逐出降级后计数 ≤15 的项；若缓存已满且本轮没逐出，则逐出计数最小的一项。被逐出项的命中计数扣 `penalty_value`。自动淘汰开启期间拒绝手动淘汰。
- **可选后台淘汰。** `auto_cache_eviction = true` 构造时启动一个后台线程。它在准入失败或定时器到点时醒来，将占用率超过 86% 视为压力，并在树锁下运行 sweep / 降级 / 最小命中计数淘汰。自适应等待时间为 8/16/32/128 秒，细节见 [docs/threading_design_notes.md](docs/threading_design_notes.md)。
- **统计。** `get_cacheHit_rate()` 是建树以来累计的缓存命中数除以链接跳转数（没有跳转时为 0；返回比例而不是百分数）。`get_backThread_alive()` 是状态标志：只有开启自动淘汰且后台线程未记录到失败时才为 true，并非操作系统的线程存活探测。
- **C ABI 外观。** `init`、`new_tree`、`destroy_tree`、`live_tree_count`、`get_capacity`，以及返回 `result_*` 的操作包装。句柄带有槽位索引和 generation，已销毁的句柄即使在槽被复用后也会被拒绝。详见头文件注释和 [docs/C_API_design.md](docs/C_API_design.md)。

## 编译与运行

以下命令假定使用 w64devkit GCC 14.2.0，工作目录为仓库根。当前源码在下列严格选项下零警告：

```powershell
g++ -std=c++20 -O2 -Wall -Wextra -Wpedantic -Werror smoke.cpp -o smoke.exe
.\smoke.exe
g++ -std=c++20 -O2 -Wall -Wextra -Wpedantic -Werror testMain.cpp -o testMain.exe
.\testMain.exe
```

2026-12-23 实测两次编译均 exit 0 且 stderr 为空；smoke 输出两行 `OK` 并 exit 0。`testMain` 是调试 demo：它启用诊断输出并在运行中打印计数器。

### 使用 extC 静态库

```powershell
# C++ 调用方：任选一个头文件，并链接静态库
g++ -std=c++20 -O2 -Wall -Wextra -Wpedantic -Werror app.cpp -Ilib lib/libCKtree256_extC.a -o app.exe
# C 调用方：包含 CKtree256_extC.h，以 C 编译，再用 C++ 驱动链接
gcc -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror -Ilib -c app.c -o app.obj
g++ app.obj lib/libCKtree256_extC.a -o app.exe
```

`CKtree256_extC.h` 采用显式实参风格：写出 `init(65535)`、`new_tree(255, false, true, false)`、`get_linkData(handle, key, 1)`、`cache_eviction(handle, false, false, 8u)`。`.hpp` 提供 C++ 默认实参和零初始化宏，并为了 NaN 默认值包含 `<math.h>`。`get_linkNode` 暂时只能由 C++ 调用；其余 extC 函数全部是 C linkage。两个头都可用于 C11 及 C++17 以上；C++ 默认实参只是便利。

要从生成的快照重新编译发布用静态库：

```powershell
g++ -std=c++20 -O2 -Wall -Wextra -Wpedantic -Werror -c _4lib_work/CKtree256_extC.cpp -o CKtree256_extC.o
ar rcs lib/libCKtree256_extC.a CKtree256_extC.o
```

这个 archive 是一份快照。改动 `classBasic.cpp`、`libs/_stack.h.cpp` 或 `lib_extC.cpp` 后，必须先重新生成 `_4lib_work/CKtree256_extC.cpp` 与两个头，再把新副本发布到 `lib/`。`.hpp` 顶部注释记录当前快照的源文件哈希。不要混用不同快照的头文件和 archive。

### C ABI 一段话

`init(max_tree_size)` 固定进程级树注册表的容量（1..UINT32_MAX-1）；成功后重复调用返回 true 但不会改容量，失败后允许重试。`new_tree` 在尚未初始化时会自动用 65535 调用 init，失败返回零句柄。`destroy_tree` 只对仍存活的匹配句柄返回 true，且不释放数据指针。操作型包装返回 `result_bool`、`result_data`、`result_node` 或 `result_double`：`progress` 0 表示句柄形态不合法，1 表示形态通过但槽已失效、未初始化或 generation 不匹配，2 表示已到达 `Tree256` 方法；`success` 只表示这次方法调用正常返回。先看 `success` 再看 `value`，`value == false` 或 `NULL` 可能是正常业务结果。注册表互斥量让所有句柄调用在进程内串行。

## 缓存与线程约定

- `privateMutex` 保护根、树结构、链接记录和 HVcache 表。`Tree256` 的 public 方法每次调用只加一次锁；private helper 假定调用方已持锁。`Tree256` 不可复制。`auto_cache_eviction = true` 时，后台线程只在状态初始化完成后启动；构造失败会清空未托管的裸指针并重新抛出异常。
- worker 在 `backThread_CV` 上用初始 16 秒超时等待。每次醒来后计算占用率与准入速度；收到淘汰请求可提前醒，并在 `privateMutex` 下执行一个周期。准入失败会设置请求并唤醒 worker。关闭时先设置 stop 标志、notify、join worker，再在锁下释放节点和缓存数组。不要在 worker 里调用会加锁的 public 方法；它不是回调 API。
- 缓存不拥有节点：被缓存的目标不能绕过移除槽记录就直接释放。`free_nodeTree`、析构和缓存校验路径在正常流程中维护这个不变式，但没有 public 的 pin 操作。`get_linkNode` 返回的裸指针在内部锁释放后仍是借用的：它与 `free_nodeTree`、析构或另一个线程改树并发时的竞争由调用方管理。
- `cache_usedSlots` 由准入和移除维护；修复畸形或不一致的缓存槽时不会调整它。不要把内部计数当作 public 不变式。`get_backThread_alive()` 报告的是 worker 失败标志，不是它是否被调度或是否有效工作。
- C++ API 用会抛异常的 `new`。extC 的操作包装捕获底层调用抛出的 C++ 异常并返回 `success = false`（如果已到达调用则 `progress == 2`）。直接调用 C++ API 仍可能收到 `std::bad_alloc`；`get_linkNode` 指针具有生命周期风险。致命故障和栈溢出不是可恢复的 C++ 异常。

## 已知缺口与 TODO

1. **没有持久化或稳定节点句柄。** 路径是逻辑坐标，但内存表示仍然用裸子节点指针和指针缓存。没有序列化器、arena/重定位布局或跨进程序列化句柄；`nodeHandle` 目前只是保留的结构布局。
2. **没有 pin 协议。** 热缓存假设被缓存的节点保持分配。缓存记录依附在树节点上；没有 public API 可以钉住 `get_linkNode` 的结果。释放目标节点或其所属树会使借用指针失效。
3. **共享的查找临时指针。** `_find_node` 仍把实例字段 `tempNodeP_4easyFind` 当作隐式临时状态。它受 `privateMutex` 保护，但重入审计和异常审计比局部变量更困难。
4. **淘汰粗粒度且仍是实验性质。** 一次 sweep 可能清掉工作集的大量条目，命中计数只是整数，自适应定时器也没有调优。2026-12-21 旧快照的基准不能证明当前性能。修复畸形槽不调整 `cache_usedSlots` 的计数不一致问题仍未解决。
5. **内存成本。** 一个节点只要有子节点就分配 256 个指针的数组（x86-64 上 2 KiB），哪怕只有一个子节点。长路径还会为每个字节前缀创建一个节点。尚未实现路径压缩、位图子节点、内存池或内存上限。
6. **递归。** `free_nodeTree` 与析构会按树深递归；很深的子树可能爆栈。建议调用方把极深的树分段释放。
7. **异常与并发限制。** C++ API 不提供 no-throw 保证。锁是每实例每调用一把；extC 又加了一把进程级 registry 锁。没有跑 TSAN，开发机也没有 ASan；历史压力报告不能证明当前源码线程安全。
8. **注册表限制。** extC 注册表为进程全局、一次成型：进程退出前不能扩容或重置，槽索引是 uint32_t，销毁后的槽最终会耗尽 64 位 generation 计数器。extC 尚未提供新的稳定节点句柄。
9. **遗留库过期。** 旧的 11 月 C++ 拆分 `_4lib_work/CKtree256.{hpp,cpp}` 以及 `lib/CKtree256.hpp` + `lib/libCKtree256.a` 在 extC/缓存更新后未重新生成。发布前需要重建或退役。
10. **测试与文档漂移。** `smoke.cpp` 和 `testMain.cpp` 是 demo，仓库里没有纳入版本管理的 extC/C 回归测试，被忽略的 `test/` 报告只是当时快照的记录。修改源码时要同步更新头文件中的快照哈希和本文档。
11. **可移植性与命名。** `time_point` 使用了 libstdc++ 实现细节 `std::chrono::_V2::steady_clock::time_point` 别名；预编译 archive 只针对 MinGW-w64 x86-64。像 `backThread_stopRepuested` 和字段拼写遗留尚未清理。
12. **链接路径与逻辑身份。** 链接保存复制的字节路径，没有修订号或内容哈希。若目标被删除后同一路径被新节点占用，旧链接会解析到新节点。无关修改不会破坏解析，但路径不是跨越节点复用的强身份令牌。

## 设计要点

- 256 路分叉每层消费一个字节；路径是显式长度的字节跨度，不是 NUL 结尾字符串。
- 跨分支链接用复制的字节路径保存目标；路径解析是逻辑机制，缓存的物理指针只是性能捷径。
- 缓存按目标命中驱动：目标命中计数超过 15 后，源节点可以记录一个指向缓存目标的指针。命中时用源节点记录的下标和 generation 对照存活槽以及目标自缓存标志；不匹配就清除旧记录并回退路径查找。
- 缓存不拥有节点。`free_nodeTree` 和树析构必须在释放节点前逐出/忘记相关缓存记录；这就是被缓存目标不能直接删除的原因。
- 路径是逻辑地址而非强对象 ID：同一路径被复用后旧链接可能指向新节点，当前没有修订号/哈希校验。
- `get_linkNode` 返回节点本身，不是槽地址；它不是跨进程序列化句柄。

## License

[MIT + NO CLAUDE License（MITNC-1.0）](LICENSE)（SPDX：`LicenseRef-MITNC-1.0`），Copyright (c) 2026 Tyupoi-Chronoce。完整许可证文本（含 Excluded Party 和 Excluded Uses 的定义）见 [LICENSE](LICENSE)。

MITNC-1.0 是带 Anthropic, PBC 及相关主体排除条款的 MIT 风格自定义许可，属于 source-available，不是 OSI 批准的开源许可。它向 LICENSE 中定义的 Excluded Party 之外的主体授予 MIT 风格的权利，不限制其他主体的商业使用。此前以 MIT License 发布的版本仍按原 MIT 条款提供。

## 致谢

本项目起源于一次关于「路径即坐标」的讨论——从 `0xCC` 乱码开始，到跨分支路径重定向，再到把热路径缓存想象成神经突触。感谢所有后续愿意一起把它做对的人。

---

**语言：** [English](README.md) · 简体中文

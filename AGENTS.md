# AGENTS.md — CKtree256 (main)

> 适用分支：main（稳定线）。
> 最后更新：2026-12-23。
> 本文件是项目级代理约定，补充用户级 ~/.dsh/AGENTS.md；重叠时项目里更具体的要求优先，但 git 安全、隐私和破坏性操作三条不得放宽。
> 读它的时机：在本仓库改代码、跑测试、更新文档、重建库或准备提交之前。

## 1. 项目是什么

CKtree256 是一个实验性的 256 叉字节基数树（byte-radix tree），C++20，单文件开发源 classBasic.cpp，命名空间 CKtree，主类 Tree256。长期设计叫 PathLink-Graph (PLG)：字节路径是逻辑坐标，跨分支链接保存一份目标字节路径；HVcache 只是把频繁命中的目标解析成带 generation 校验的指针快捷路径。

当前状态是 pre-alpha。已经实现按路径读写/清除数据、创建子数组、复制路径的 link、单跳/多跳取数据、递归释放子树、命中计数触发的缓存准入、手动缓存淘汰，以及可选的每树后台淘汰 worker。另有一个实际已编译并测试过的 C ABI 外观（extC）：进程级句柄注册表、new_tree/destroy_tree 和带 progress/success/value 的 result_* 包装。
当前许可证已从 MIT 切换为 **MIT + NO CLAUDE License (MITNC-1.0)**（SPDX：`LicenseRef-MITNC-1.0`），Copyright (c) 2026 Tyupoi-Chronoce。以 LICENSE 原文为准；MITNC-1.0 是 source-available 的自定义许可，不是 OSI 开源许可。此前已按 MIT 发布的版本仍适用当时的 MIT 授权，不因这次变更而改变。

还没有：持久化、稳定节点句柄或 pin、路径 revision/hash 校验、内存上限、路径压缩、正式回归测试框架、CMake/CI、TSAN/ASan 结果。API 和 ABI 仍会变化，不用于生产。

工作区：

- main 工作树：D:/ProgramOBJs__Local/CKtree256_mainT（本文件所在分支）。
- _with_template_dataType 是模板实验线，工作树通常是 D:/ProgramOBJs__Local/CKtree256；不要把实验改动直接搬进 main。
- 先跑 git worktree list 和 git status -sb，确认目录、分支和未提交改动。

## 2. 文件所有权和事实来源

| 路径 | 角色 | 规则 |
|---|---|---|
| classBasic.cpp | C++ 实现的唯一逻辑事实来源 | 改行为改这里；按第 3 节副本规则，除非用户当前明确授权直接改。当前 1106 行。 |
| libs/_stack.h.cpp | 节点池指针栈，被 classBasic.cpp 包含，用于缓存空闲槽索引栈 | 同 classBasic.cpp；不要忽略它对构造函数和析构的影响。 |
| lib_extC.cpp | extC 实现：C ABI 类型、注册表、包装函数 | 当前 444 行；源码快照与实际头文件必须配套。有两个历史 unused helper；不要擅自把其编译警告当成新回归。 |
| _4lib_work/CKtree256_extC.cpp | 生成的独立静态库源码（classBasic + stack + extC） | 不手写第二套逻辑。底层源或 extC 改变后要重新生成并重新编译；当前快照 64487 B。 |
| _4lib_work/CKtree256_extC.h、CKtree256_extC.hpp | 两种实际已发布的 extC 头：C-first 显式实参版 / C++ 便利版 | 两者都供 C11 与 C++17+；.h 必须显式传全参，.hpp 在 C++ 下提供默认实参和初始化便利；ABI 相同，不能同 TU 同 include。.hpp 顶部注释记录快照源哈希。 |
| lib/CKtree256_extC.h、CKtree256_extC.hpp、lib/libCKtree256_extC.a | 发布副本和预编译静态库 | .a 是 MinGW-w64 x86-64 / GCC 14.2.0 快照；不手改，由生成的 cpp 重建。头文件改注释不要求重建 archive，但声明/ABI 改动必须重建。 |
| docs/C_API_design.md | 现在的 extC API reference，不是未实现草案 | 行为变化后更新；源行号只是辅助，引用前读源码。 |
| docs/threading_design_notes.md | 已实现的锁、worker、缓存准入/淘汰说明与边界 | 不要把它改回“将来计划”；实现变化就同步。 |
| README.md、README.zh-CN.md | 用户文档（中英双份） | 公开行为、构建命令、限制变化后两份同步；明确要求更新 README 时可直改。 |
| smoke.cpp | DSH 维护的 public API 冒烟测试 | 直接 include classBasic.cpp，不链接库；不削弱现有断言，任务允许时再扩展。 |
| testMain.cpp | 用户自己的实验入口 | 默认不编辑；除非当前请求明确要求。 |
| version.md | 版本标记 | 只在用户明确要求改版本/发版时改。 |
| introduction.md | 本地早期设计讨论，被 gitignore | 不提交、不外发；不要当当前设计事实。 |
| *_Copy4AW.* | 旧副本/临时副本，gitignore | 不作事实来源，不提交。 |

旧 _4lib_work/CKtree256.hpp + .cpp 和 lib/CKtree256.hpp + lib/libCKtree256.a 是 2026-11 的 C++ 拆分，落后于当前 extC、缓存和 worker，不要链接或当成当前库。test/ 下其实是 2026-12-21 的 ignore 历史测试快照，只当历史记录，不能当本轮证据。

## 3. 修改文件的硬规则

1. 先读后改，不凭旧记忆或旧行号猜当前实现。
2. 默认：修改已有项目文件前先在同目录生成 原名_Copy4AW.后缀，只改副本，原件由用户合并；合并一致后默认删副本。新建文件和 .dsh/ 内部文件例外。用户当前请求明确授权直接改时以该授权为准（2026-12-23 已授权直接改 README、docs 和 extC 头注释；同日用户明确要求将 LICENSE 从 MIT 改为 MITNC-1.0，已改；未授权提交）。
3. 不执行 commit / push / 建远程库 / reset --hard / filter-repo / 强推 / 删分支，除非用户当前回合明确委托；代做前备份，并报告已代做/未推送/改动未提交。
4. 破坏性操作先核对绝对路径，优先可恢复方式；不清理来源不明的历史文件。
5. 不引入第三方依赖、构建系统、CMake、CI 或新线程模型，除非任务明确要求；保持“单源 + 手写/生成快照 + 静态库”。
6. 临时探针、.o、.exe、测试输出放 TEMP 或已忽略位置，不要留在源码树。
7. 修改已存在的 .cpp 后，不要顺手清理旧拼写、重构无关函数或改 testMain.cpp。

## 4. 构建和验证

本机工具链：C:/mingw64/w64devkit/bin/g++.exe，GCC 14.2.0；也可用 gcc 编 C。项目的 C++ 变更必须在 -Werror 下零警告。当前验证 flags：

-std=c++20 -O2 -Wall -Wextra -Wpedantic -Werror

### 4.1 单文件源、smoke 和 testMain

在 main 工作树根：

- g++ -std=c++20 -O2 -Wall -Wextra -Wpedantic -Werror smoke.cpp -o smoke.exe
- ./smoke.exe（PowerShell 写 .\smoke.exe）
- g++ -std=c++20 -O2 -Wall -Wextra -Wpedantic -Werror testMain.cpp -o testMain.exe
- ./testMain.exe（PowerShell 写 .\testMain.exe）

smoke 必须 exit 0，并且输出恰好包含：
[smoke] put_data / get_data / erase_data / createChildren / link_node / get_linkNode / free_nodeTree OK
[smoke] target-side hitCounts_4beJumped admission, cache hit, relink and cached-target free OK

testMain.cpp 是带诊断输出的 demo，不是覆盖来源；它可编译并 exit 0 不等于所有边界正确。需要边界验证就写 TEMP 探针。

### 4.2 extC 头和静态库

当前发布静态库由生成的 _4lib_work/CKtree256_extC.cpp 构建：

- g++ -std=c++20 -O2 -Wall -Wextra -Wpedantic -Werror -c _4lib_work/CKtree256_extC.cpp -o CKtree256_extC.o
- ar rcs lib/libCKtree256_extC.a CKtree256_extC.o

C++ consumer：g++ -std=c++20 -O2 -Wall -Wextra -Wpedantic -Werror app.cpp -Ilib lib/libCKtree256_extC.a -o app.exe
C consumer：gcc -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror -Ilib -c app.c -o app.obj，然后用 g++ app.obj lib/libCKtree256_extC.a -o app.exe 链接。
头文件语法检查：g++ -std=c++20 ... -fsyntax-only；gcc -std=c11 ... -fsyntax-only。

两份头都可用于 C11 与 C++17+。.h 是显式实参风格：init(65535)、new_tree(255,false,true,false)、get_linkData(h,k,1)、cache_eviction(h,false,false,8u)。.hpp 在 C++ 下提供默认实参/初始化宏；不要在一份 TU 同时 include .h 和 .hpp。get_linkNode 目前故意没有 extern "C"，只在 C++ 可见；其他 15 个函数和常量是 C linkage。不要为了“统一”给它加 EC。

注意：直接 g++ ... -Werror -c lib_extC.cpp 仍有原有的 unused packNodeHandle / isValidPath 警告；生成的 _4lib_work/CKtree256_extC.cpp 把两个 helper 标了 [[maybe_unused]]，严格构建发布库可通过。不要把生成的 .cpp/.h 当成第二手写源去改逻辑。

### 4.3 本机限制

- 没有 ASan（-lasan 不可用），不要声称跑过 AddressSanitizer；没有 TSAN 结果。
- 访问冲突可能被 Windows WER 挂起而不是立刻退出；需要拿 0xC0000005 的临时探针先 SetUnhandledExceptionFilter / SetErrorMode(SEM_NOGPFAULTERRORBOX)。
- 没有正式测试框架、CMake、CI；只能引用实际命令、退出码和输出。
- 源码中的 time_point 用 libstdc++ 私有 std::chrono::_V2::steady_clock::time_point；别声称跨标准库可移植。

## 5. 当前 API 与不可破坏的契约

C++ 实现的 public 入口（以 classBasic.cpp 为准）：

- 构造 Tree256(size_t HVcache_size=HVcache_minSize, bool Auto_Cache_Eviction=false, bool use_HVcacheStack_2speedUP=false, bool print_debugInfo=false)；Tree256 不可复制。能抛异常；cache 长度由 max(255, HVcache_size) 决定。
- bool createChildren(uint8_t* path, size_t length)；path 对应节点必须已存在，有子数组则返回 true，否则分配 256 个 nullptr 的数组；不会创建中间节点。
- bool put_data(uint8_t*, size_t, Type*)；data 非空，创建缺失的中间节点并把非拥有指针写到该路径；覆盖不释放旧数据；分配可抛 std::bad_alloc，不保证失败时完整回滚。
- Type* get_data(uint8_t*, size_t)；路径缺失和节点无 data 都返回 nullptr；不拥有返回值。
- bool erase_data(uint8_t*, size_t)；只清 dataP，不删节点、不剪枝；路径存在即 true。
- bool link_node(uint8_t* dst, size_t dstLen, uint8_t* target, size_t targetLen)；两端节点都要存在，复制目标路径，替换旧链接并释放旧路径；分配可抛 bad_alloc。
- treeNode* get_linkNode(uint8_t*, size_t)；源节点的目标节点，裸指针；可能为 nullptr（无链接/目标被删/源不存在）。返回后锁已释放；无 pin；目标 free 或树销毁后失效。不要把它当稳定句柄。
- Type* get_linkData(uint8_t*, size_t, size_t jump_times=1)；jump=0 读起点数据，否则恰跳 jump_times 次；任一跳断/数据无则 nullptr；每跳走 _get_linkNode，会更新命中统计。
- bool free_nodeTree(uint8_t*, size_t)；递归释放非根子树、复制路径和对应缓存记录，不释放用户 data；根/不存在返回 false；深树可能栈溢出。
- bool cache_eviction(bool sweep=false, bool hit_downGrade=false, uint8_t penalty_value=8u)；auto_cache_eviction=true 时不做并返回 false。
- float64_t get_cacheHit_rate()；没有 link 跳转时返回 0.0，否则累计 cacheHit / linkJump，不是百分比。
- bool get_backThread_alive()；只是 auto_cache_eviction ? !backThread_failed : false 状态标志，不是 OS 存活探测。

通用路径契约：路径是 uint8_t 字节序列 + 显式 size_t length；nullptr+0 是根，nullptr+正长度非法（但 _node_isExist 本身拒绝 nullptr，public 的 0 长度路径由 _find_node 先处理）；0x00 是普通字节。数据指针非拥有：树从不 delete 数据对象。路径不是跨删除/复用的强身份：无 revision/hash，目标被删后同路径新节点可能继承旧链接。

extC API：实际类型是 TreeHandle_large { uint64_t generation; uint32_t slot_index; }（generation 是 8 字节，slot_index 4 字节；x86-64 sizeof 16，含对齐填充，不是打包 64 位整数）。init 设置进程级 registry 容量（1..UINT32_MAX-1，一次性，不能 resize/reset）；new_tree 未初始化时自动 init(65535)，用完槽返回零句柄；destroy_tree 只接受活的匹配 generation，槽可复用且旧代被拒绝；generation 为 UINT64_MAX 的槽 retired。每个 result_* 的 progress 0=句柄形态不合法，1=形态通过但未初始化/槽无树/generation 不匹配，2=方法已调用；success=true 只表示调用正常返回，value=false/NULL/NaN 可能是正常业务值。操作包装对整个锁内检查+调用 try/catch(...)，普通 C++ 异常返回 success=false（到达方法则 progress=2）。registry 用单个全局 mutex，把不同树也串行化；destroy_tree 锁外析构 Tree256；init/new_tree/destroy_tree/live_tree_count/get_capacity 不是 result_*。详细信息在 docs/C_API_design.md。

## 6. 缓存、线程和生命周期现状

- HVcache 实际分配 size0f_HVcache+1 个 treeNode*，槽 0 哨兵；有效槽 1..size。额外 *_aliveState、*_generation 数组；可选 _stack<size_t> HVcache_freeSlots_stack 存空闲索引（当 speedUp 开）。缓存命中仍校验 alive/pointer/generation、目标 self_in_cache/self_cacheIndex。
- 目标 hitCounts_4beJumped 饱和递增到 > minCounts_move2cache(15) 后，_put2cache 会把目标放入空槽并让源记录 linkNode_cacheIndex/Generation 和 is_linkNode_targetCached。若无空槽且 auto 开，则 ++cache_admissionFailures、backThread_evictionRequested=true、notify_one。命中时累计 cacheHit_timesCount 和 linkJump_timesCount；过期记录清掉后回退路径解析。它不是 LRU。
- cache_eviction：hit_downGrade 把所有活命中计数 *=0.8（整数截断）；sweep 逐出计数 <=15 的槽，被逐出的计数再减 penalty（floor 0）；sweep 没逐出且表满则逐出 least-hit 一个；返回值 true 表示至少逐出一项。它还会修 broken slots（alive 与 pointer 不一致），但已知修这些分支不调整 cache_usedSlots；这是遗留问题。
- 自动模式默认关。构造 auto_cache_eviction=true 时，所有数组/栈初始化后、unique_ptr 还拥有后备存储时在 try 内启动 std::thread(&Tree256::_thread_loop,this)；线程构造抛异常时 catch 清空裸成员指针再 throw，让 unique_ptr 释放；成功后才 release。每实例最多一个 worker（无线程池），_thread_loop noexcept，内部 catch(...) 置 backThread_failed=true。
- worker 持 privateMutex，在 backThread_CV.wait_for 上等；初始 16 秒超时，谓词检查 backThread_evictionRequested || backThread_stopRepuested；醒来按 cache 占用和 usedSlots 增速在 8/16/32/128 秒间调等待；need_eviction = request || occupancy > 0.86；need_eviction 为真时调用 _cache_eviction(true,true)（默认 penalty 8）；否则 running_times%5==0 做 sweep（penalty 4），else 若 %7==0 做 sweep（penalty 8），else 若 %3==0 做 hit_downGrade（penalty 4），其余轮不做事。
- 析构：在锁内置 backThread_stopRepuested=true 并释放锁后 notify_all；在拿 privateMutex 之前 join（worker 可能持有该锁）；再拿锁 _free_nodeTree(&rootNodeP)，delete[] cache 数组/alive/generation。lock 顺序不能反过来；不要在 worker 内调用会加锁的 public API。
- privateMutex 保护树结构、链接记录、HVcache、统计和 worker 状态。public 方法每次只取该锁一次，private helper 要求调用方持锁且不得再锁。_find_node 仍用 tempNodeP_4easyFind 字段做隐式 scratch（锁保护，但不是局部变量）；注意异常/重入。
- 没有 pin，缓存不拥有节点；free_nodeTree、析构和缓存校验路径会在正常流程维护 cache 不变量，但没有 public pin。返回的 get_linkNode 指针跨线程与 free/析构竞态由调用方承担。
- _tree_IDG 已用 atomic。线程和缓存只在普通成功路径和临时探针上实测过；没有 TSAN/ASan，不能声称完整线程安全。

## 7. 文档、快照和库同步

用户明确要求更新文档（2026-12-23）：README 中英文、docs/C_API_design.md、docs/threading_design_notes.md、AGENTS.md 和两版 extC 头注释已经按当前实际实现更新。之后 public 行为或内部关键逻辑变化，按顺序：

1. README.md 和 README.zh-CN.md 两份同步，状态/构建/限制/TODO 都要一致。
2. docs/C_API_design.md（事实参考）和 docs/threading_design_notes.md（线程/缓存行为）检查是否漂移。
3. smoke.cpp 是否仍通过，是否补最小覆盖；不要削弱已有断言。
4. 重建生成的 _4lib_work/CKtree256_extC.cpp（classBasic + libs/_stack.h.cpp + lib_extC.cpp 的当前快照）；_4lib_work 与 lib 的两个头文件副本同步；重新编译 .a 并跑 C++ 和 C consumer。新的头注释中 snapshot 源 SHA/size 要与实际一致。
5. 旧 _4lib_work/CKtree256.* 和 lib/libCKtree256.a 仍是过期遗留，别误改/误发为当前。
6. version.md 只在用户要求发版时改。

docs 里的行号只是辅助，引用前重新读源码。旧 test/ 报告不要当当前证据。

## 8. Git 和工作区

- 先用 git worktree list / git status -sb 确认 main 或 template 工作区；不要跨工作区 git switch。
- 默认不 commit / push / merge / rebase / amend 已推送提交 / force push；只有用户当前回合明确委托才做，报告写清状态。
- 提交前看 git status --short、git diff --cached --stat、git diff --cached --check。VSCode 的 Commit 只提交 staged。
- 只 stage 当前请求相关文件，不顺手 git add -A；不要碰未知历史或别人的未提交改动。
- .gitattributes 中 filter.stripws 会对 C++ 去尾空白，*.md 设 whitespace=-trailing-space；不要为“干净”删 Markdown 两空格硬换行。
- 不删或重置未知历史；FS_STALE_VERSION 时先重读再重试。

## 9. 代码风格和改动边界

- 保持 Tree256、treeNode、private helper 前缀 _、C++20 单文件源等既有风格；不要为现代化整体改写。
- 最小改动，不顺手重命名/格式化/重构无关函数。
- 注释可解释前置条件、失败模式、锁和生命周期；用户回复中文，代码注释可用英文（2026-12-23 用户要求 extC 头注释英文）。
- 新 API 前先定清楚路径语义、数据所有权、失败/异常语义、锁、缓存和句柄生命周期；说不清先写设计。
- 测试优先放 smoke.cpp（若任务允许）或 TEMP 探针；testMain.cpp 留给用户。

## 10. 当前已知缺口（别把 TODO 当完成）

- 无持久化/稳定节点句柄/pin；extC 也只提供实例句柄。get_linkNode 是瞬时裸指针且 C++ only。
- 无路径 revision/hash：目标删除后同路径新节点会让旧链接解析过去。
- cache_usedSlots 在 broken-slot 修复分支不维护（见 _cache_eviction 的 !alive/node==nullptr 修复）。
- 每个节点有子数组就分配 256 指针（x86-64 2 KiB）；无路径压缩/位图/pool/内存上限。很深子树递归爆栈风险已知，调用方应分段释放。
- tempNodeP_4easyFind 仍是隐式共享 scratch；_find_node 有重复遍历。
- worker 为每实例一线程，自适应周期未调；无 TSAN/ASan、无正式并发压力证据。get_linkNode 与并发 free/析构不安全。
- extC 全局单 mutex 串行所有句柄调用；错误码只有 progress/success/value，无法细分失败；registry 不能重置；get_linkNode 暂不导出 C 符号；lib_extC.cpp 直接 strict 编译有历史 unused helper 警告（生成的库源码加 maybe_unused 后通过）。
- 旧 C++ split 库过期；test/ 是旧快照且 ignored；没有 checked-in extC/C 回归测试。
- time_point 用 libstdc++ 内部类型；预编译 archive 只保证 MinGW-w64 x86-64 GCC 14.2.0。
- 源码中 backThread_stopRepuested 等旧拼写仍在，别把它们当新错字批量重命名。

## 11. 交付和汇报

被要求“看一下/审查”时只读，除非用户明确授权改；结论先行，列 P0/P1/P2，给 文件:行号、命令输出或哈希证据，写明未验证项。

被要求改时按当前授权的副本规则；报告：结论（改了什么、是否通过）/ 证据（命令、退出码、关键输出、文件哈希或行号）/ 遗留隐患 / 未验证项 / 下一步或待用户决定。

无证据就不要写“已通过/全部正确”。不要用“应该/大概/可能”代替实测；不确定就写“未验证”。

# CKtree256

English · [简体中文](README.zh-CN.md)

An experimental 256-way byte-radix tree with path-addressed cross-branch links and an in-tree hot-path cache. It is a C++20 prototype with a small C ABI facade, not a production-ready index.

## Overview

The long-term design is called **PathLink-Graph (PLG)**: each tree edge consumes one byte of a path, so a key is an explicit byte sequence (0x00 is an ordinary byte) and the tree depth equals its length. Nodes can store a non-owning data pointer, a lazily allocated 256-entry child array, and a link target represented by a copied byte path. A link can be followed directly (`get_linkNode`) or as a jump chain ending in data (`get_linkData`). Frequently hit targets are promoted into a bounded pointer cache; repeated path resolution can then take a cached, generation-checked shortcut.

**Status:** pre-alpha. The API and ABI are still changing; do not use it in production. The latest changes are listed in [version.md](version.md). This README describes the source tree as of 2026-12-23.

## Repository layout

| Path | What it is |
|---|---|
| [classBasic.cpp](classBasic.cpp) | The C++ implementation (`CKtree::Tree256`, `CKtree::treeNode`). This is the source of truth for the tree. |
| [libs/_stack.h.cpp](libs/_stack.h.cpp) | Small pointer-stack implementation with a node pool, included by `classBasic.cpp` and used for the optional cache free-slot index stack. |
| [lib_extC.cpp](lib_extC.cpp) | C ABI facade: handle registry, lifecycle functions and `result_*` wrappers around `Tree256`. It includes `classBasic.cpp`. |
| [_4lib_work/CKtree256_extC.h](_4lib_work/CKtree256_extC.h) | Explicit-argument (C-first) public header; C11 and C++17+, no defaults or macros. |
| [_4lib_work/CKtree256_extC.hpp](_4lib_work/CKtree256_extC.hpp) | ABI-compatible convenience header with C++ default arguments and initialization macros. Do not include both headers in one translation unit. |
| [_4lib_work/CKtree256_extC.cpp](_4lib_work/CKtree256_extC.cpp) | Self-contained generated snapshot of `classBasic.cpp` + `libs/_stack.h.cpp` + `lib_extC.cpp` used to build the static library. |
| [lib/CKtree256_extC.h](lib/CKtree256_extC.h), [lib/CKtree256_extC.hpp](lib/CKtree256_extC.hpp), [lib/libCKtree256_extC.a](lib/libCKtree256_extC.a) | Published copies of the current headers and the prebuilt static archive (MinGW-w64 x86-64, GCC 14.2.0). |
| [docs/C_API_design.md](docs/C_API_design.md) | Reference for the implemented extC API and its lifetime rules. |
| [docs/threading_design_notes.md](docs/threading_design_notes.md) | Implemented lock, worker, cache-admission and eviction behaviour, with limits. |
| [smoke.cpp](smoke.cpp), [testMain.cpp](testMain.cpp) | Standalone demos that include `classBasic.cpp`: a compact success-path smoke test and a verbose debug/statistics demo. They are not an exhaustive test suite. |
| [version.md](version.md), [AGENTS.md](AGENTS.md) | Change notes and project working rules. |

The `test/*.md` reports are historical snapshot records from 2026-12-21 and are ignored by git. They are not results for the current source. The old `_4lib_work/CKtree256.cpp` + `_4lib_work/CKtree256.hpp` and `lib/libCKtree256.a` are a November 2026 legacy C++ split without the current extC/cache-worker API. Do not link them as the current library.

## What works today

- **Explicit byte paths.** Every key is `(uint8_t* bytes, size_t length)`. `NULL` with length 0 is the root. `NULL` with a positive length is invalid. Embedded NUL bytes and non-ASCII bytes are allowed.
- **Tree and values.** `createChildren`, `put_data`, `get_data`, `erase_data`, and `free_nodeTree`. `put_data` creates missing intermediate nodes and stores a non-owning `Type*` (`void*`); it rejects a null data pointer. A later `put_data` overwrites the old pointer without freeing it. `erase_data` clears only the stored pointer; it does not prune nodes or links. `get_data` returns `nullptr` both for a missing node and for a node with no data.
- **Path links.** `link_node(sourceKey, targetKey)` requires both nodes to exist, copies the target path, and lets a later call replace the source link. `get_linkNode` returns the linked target as a borrowed `treeNode*`. `get_linkData(key, jump_times = 1)` follows that many links and returns the last node's data (`0` reads the starting node directly). Missing links or missing data produce `nullptr`. Links are not pinned; removing the target leaves the link unresolved.
- **Subtree cleanup.** `free_nodeTree` removes a non-root subtree, including descendants, copied external paths and their cache state. It never frees the data pointers, and it rejects the root. The walk is recursive; deep trees can exhaust the call stack.
- **Hot-path cache.** Each `Tree256` has a pointer table of effective size `max(HVcache_size, HVcache_minSize)`, with `HVcache_minSize == 255`. A link-target hit count above `minCounts_move2cache` (15) makes a target eligible for admission. Cache hits verify the source record, slot generation and target state, then return the cached target; stale records fall back to path resolution and are cleared. This is an experimental hit-count cache, not LRU.
- **Cache control.** `cache_eviction(sweep = false, hit_downGrade = false, penalty_value = 8u)` can lower every hit count by 20% (`count *= 0.8`), evict entries at or below 15 in a sweep, and otherwise evict the least-hit entry when the table is full. Evicted entries lose `penalty_value` hits. Manual eviction is refused while automatic eviction is enabled.
- **Optional background eviction.** Constructing a tree with `auto_cache_eviction = true` starts one worker. It wakes on admission failure or a timer, treats occupancy above 86% as pressure, and runs sweep/downgrade/least-hit cycles under the tree mutex. Details and the adaptive 8/16/32/128-second wait are in [docs/threading_design_notes.md](docs/threading_design_notes.md).
- **Statistics.** `get_cacheHit_rate()` is cumulative cache hits divided by link jumps (0 for no jumps yet; a ratio, not a percentage). `get_backThread_alive()` is a status flag: true only when automatic eviction was enabled and the worker has not recorded a failure, not an OS liveness probe.
- **C ABI facade.** `init`, `new_tree`, `destroy_tree`, `live_tree_count`, `get_capacity`, and the `result_*` operation wrappers. Handles carry a slot index and generation, so a destroyed handle is rejected even after its slot is reused. See the header comments and [docs/C_API_design.md](docs/C_API_design.md).

## Building and running

All examples assume w64devkit GCC 14.2.0 and a shell in the repository root. Current source builds with zero warnings under:

```powershell
g++ -std=c++20 -O2 -Wall -Wextra -Wpedantic -Werror smoke.cpp -o smoke.exe
.\smoke.exe
g++ -std=c++20 -O2 -Wall -Wextra -Wpedantic -Werror testMain.cpp -o testMain.exe
.\testMain.exe
```

On 2026-12-23 both builds exit 0 with no diagnostics; smoke prints its two `OK` lines and exits 0. `testMain` is a debug run: it enables diagnostic output and prints counters while it executes.

### Using the extC static library

```powershell
# C++ caller: either header, link the archive
g++ -std=c++20 -O2 -Wall -Wextra -Wpedantic -Werror app.cpp -Ilib lib/libCKtree256_extC.a -o app.exe
# C caller: include CKtree256_extC.h, compile as C, link with the C++ driver
gcc -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror -Ilib -c app.c -o app.obj
g++ app.obj lib/libCKtree256_extC.a -o app.exe
```

`CKtree256_extC.h` is explicit-argument style: write `init(65535)`, `new_tree(255, false, true, false)`, `get_linkData(handle, key, 1)` and `cache_eviction(handle, false, false, 8u)` exactly. The `.hpp` provides C++ default arguments and zero-initialization macros, and includes `<math.h>` for its NaN default. `get_linkNode` is temporarily C++-only. All other extC functions have C linkage. Both headers are usable from C11 and C++17 or later; the C++ defaults are a convenience only.

To rebuild the published archive from the generated snapshot:

```powershell
g++ -std=c++20 -O2 -Wall -Wextra -Wpedantic -Werror -c _4lib_work/CKtree256_extC.cpp -o CKtree256_extC.o
ar rcs lib/libCKtree256_extC.a CKtree256_extC.o
```

The archive is a snapshot. After changing `classBasic.cpp`, `libs/_stack.h.cpp` or `lib_extC.cpp`, regenerate `_4lib_work/CKtree256_extC.cpp` and both headers before publishing new copies into `lib/`. The `.hpp` top comment records the source hashes of the current snapshot. Do not mix headers or archives from different snapshots.

### C ABI in one paragraph

`init(max_tree_size)` fixes the process-wide tree registry capacity (1..UINT32_MAX-1); after success it returns true without resizing, and a failed attempt can be retried. `new_tree` auto-initializes with 65535 entries if needed and returns a zero handle on failure. `destroy_tree` returns true only for a live matching handle and leaves data pointers untouched. Operation wrappers return `result_bool`, `result_data`, `result_node` or `result_double`: `progress` is 0 for a bad handle shape, 1 for a stale/bad slot or uninitialized registry, and 2 once the `Tree256` method was reached; `success` only says that method returned normally. Always check `success` and then `value` (`value == false` or `NULL` is a normal result). The registry mutex serializes every handle-based call across all trees.

## Cache and threading contracts

- `privateMutex` protects the root, tree structure, link records and the HVcache table. Public `Tree256` methods lock it once per call; private helpers assume the caller holds it. `Tree256` is non-copyable. Constructing with `auto_cache_eviction = true` starts the worker only after its state is initialized; construction failure rethrows after clearing unowned pointers.
- The worker waits on `backThread_CV` with an initial 16-second timeout. After each wake it computes occupancy and admission speed, wakes early on an eviction request, and runs a cycle under `privateMutex`. Admission failure sets the request and notifies the worker. Shutdown sets the stop flag, notifies, joins the worker, then frees nodes and cache arrays. Do not call locking public methods from inside the worker; it is an implementation detail, not a callback API.
- The cache is non-owning: a cached target must not be freed without removing its cache slot. `free_nodeTree`, destruction and the cache-validation path maintain that invariant in normal operation, but there is no public pin operation. A `get_linkNode` pointer remains borrowed after the internal lock is released: using it concurrently with `free_nodeTree`, destruction or another thread changing the tree is the caller's race to manage.
- `cache_usedSlots` is maintained by admission/removal; repairing malformed or inconsistent cache slots does not adjust it. Do not rely on internal counters as a public invariant. `get_backThread_alive()` reports the worker failure flag, not whether the thread is schedulable or productive.
- The C++ API uses throwing allocation (`new`). The extC operation wrappers catch C++ exceptions from the underlying call and return `success = false` (with `progress == 2` if the call was reached). `std::bad_alloc` may still propagate from direct C++ API calls; `get_linkNode` references are lifetime-sensitive. Fatal faults and stack overflow are not recoverable C++ exceptions.

## Known gaps and TODO

1. **No persistence or stable node handles.** Paths are logical coordinates, but the in-memory representation still uses raw child pointers and a pointer-based cache. There is no serializer, arena/relocation layout or process-independent handle; `nodeHandle` is a reserved layout only.
2. **No pinning protocol.** The hot cache assumes cached nodes stay allocated. Cache membership bookkeeping lives on tree nodes; there is no public API to pin a `get_linkNode` result. Freeing the target or its owning tree invalidates borrowed pointers.
3. **Shared find scratch pointer.** `_find_node` still uses the per-instance `tempNodeP_4easyFind` field as implicit scratch state. It is protected by `privateMutex`, but reentrancy and exception auditing remain harder than with a local pointer.
4. **Eviction is coarse and experimental.** A sweep can discard a large part of the working set, hit counts are simple integers, and the adaptive timer is not tuned. Benchmark results from the older 2026-12-21 snapshot do not establish current performance. The inconsistent `cache_usedSlots` accounting on malformed-slot repair is unresolved.
5. **Memory cost.** Each node with children allocates a 256-pointer array (2 KiB on x86-64) even if it has one child. Long paths also create a node per byte prefix. No path compression, bitmap children, pool allocator or memory cap is implemented.
6. **Recursion.** `free_nodeTree` and destruction recurse with tree depth; a very deep subtree can overflow the stack. Callers were advised to free deep trees in smaller pieces.
7. **Exception and concurrency limits.** The C++ API is not a no-throw API. Locking is per call and per tree; the extC facade adds one registry-wide mutex. There is no TSAN run, ASan is unavailable on the development machine, and the historical stress reports cannot prove thread safety for the current source.
8. **Registry limits.** The extC registry is process-global and one-shot: it cannot be resized/reset until process exit, slots are uint32_t-indexed, and a destroyed slot eventually exhausts its 64-bit generation counter. There is no new stable node handle from extC.
9. **Stale legacy artifacts.** The old November C++ split in `_4lib_work/CKtree256.{hpp,cpp}` and `lib/CKtree256.hpp` + `lib/libCKtree256.a` was not rebuilt after the extC/cache work. Rebuild or retire it before release.
10. **Tests and docs drift.** `smoke.cpp` and `testMain.cpp` are demos; there is no checked-in extC/C regression suite, and the ignored `test/` reports are point-in-time records. The header snapshot hashes and this document must be updated together with source changes.
11. **Portability and naming.** `time_point` uses a libstdc++ implementation-specific `std::chrono::_V2::steady_clock::time_point` alias; the shipped archive targets MinGW-w64 x86-64 only. Internal names such as `backThread_stopRepuested` and field spelling leftovers are not cleaned up.
12. **Linking path and logical identity.** A link stores a copied byte path without a revision or content hash. If a target is deleted and a new node later occupies the same path, the old link resolves to that new node. Unrelated edits are safe, but a path is not a strong identity token across reuse.

## Design notes

- 256-way fanout consumes one byte per level; a path is a byte span rather than a NUL-terminated string.
- A cross-branch link stores the target's byte path as copied data. Path resolution is the logical mechanism; a cached physical pointer is only a performance shortcut.
- Cache admission is target-hit driven: after a link target's hit count goes above 15, the source node can record a pointer to the cached target. Hits validate the source's cached index and generation against a live slot and the target's self-cache flags; otherwise the source clears the stale record and looks up the path.
- The cache is non-owning. `free_nodeTree` and tree destruction must evict/forget affected records before nodes are freed. This invariant is why cached targets cannot simply be deleted while still cached.
- Paths are logical addresses, not strong object IDs: reuse of the same path can make an old link point at a new node. No revision/hash validation is implemented.
- `get_linkNode` returns the node itself, not a slot address. It is not a stable cross-process handle.

## License

[MIT + NO CLAUDE License (MITNC-1.0)](LICENSE) (SPDX: `LicenseRef-MITNC-1.0`), Copyright (c) 2026 Tyupoi-Chronoce. See [LICENSE](LICENSE) for the full text, including the definitions of Excluded Parties and Excluded Uses.

MITNC-1.0 is a source-available, custom MIT-style license with an exclusion for Anthropic, PBC and related parties as defined in the LICENSE. It is not an OSI-approved open-source license. It grants MIT-style permissions to everyone other than those Excluded Parties and does not restrict other commercial use. Earlier versions distributed under the MIT License remain available under those terms.

## Acknowledgements

The project started as a discussion about "path as coordinate" - from `0xCC` mojibake, to cross-branch path redirection, to imagining the hot-path cache as a synapse. Thanks to everyone who is willing to help get it right.

---

**Languages:** English · [简体中文](README.zh-CN.md)

# CKtree256 extC API reference

Status: implemented public-facade reference, updated 2026-12-23. This document replaces the 2026-11-16 v0.1 design draft. That older draft described packed `uint64_t` handles, a fixed `CKTREE_MAX_INSTANCES`, `shared_ptr` storage and `cktree_*` status codes; none of that is the shipped interface. The current facade is in [lib_extC.cpp](../lib_extC.cpp) and the headers below.

The implementation snapshot covered here was built from `classBasic.cpp` SHA-256 `b7965cb8...d051f`, `libs/_stack.h.cpp` SHA-256 `633f28f7...e1462`, and `lib_extC.cpp` SHA-256 `b583e322...0d8368`. Comments added to the headers after that build leave the ABI unchanged. Source line references point at `classBasic.cpp` as of this date; use the function names when lines drift.

## Header choice and ABI

| File | Audience | Notes |
|---|---|---|
| `CKtree256_extC.h` | C11 and C++17+ | C-first, explicit arguments. No default arguments, no default-member-initializer macros and no `<math.h>`. |
| `CKtree256_extC.hpp` | C++17+ | Convenience form of the same ABI. C++ default arguments and initialization macros set the defaults listed below. Includes `<math.h>` for `NAN`. |
| `lib/libCKtree256_extC.a` | Windows x86-64 build here | Static archive built with MinGW-w64 GCC 14.2.0. Link it after your source/object file. |

Both headers guard distinct names, but declare the same structs and functions: **do not include both in one translation unit**. C compiles with a C compiler and can pass the resulting object to `g++` for the final link (`libCKtree256_extC.a` uses C++ runtime code).

All exported functions have C linkage except `get_linkNode`, whose definition deliberately has no `extern "C"`; it is temporarily C++-only. Its declaration lives after the `extern "C"` block and inside `#ifdef __cplusplus`. Do not write a C prototype for it or assume the other names are C++ mangled.

`node` is an opaque `struct CKtree256_treeNode *` for C and a `CKtree::treeNode *` alias for C++. `Type` is `void`. `nodeHandle` is a reserved struct layout; no function accepts or returns it in this version.

Natural struct layout on the shipped x86-64 build (checked with static_assert):

| Type | sizeof | Meaning |
|---|---:|---|
| `TreeHandle_large` | 16 | An 8-byte `uint64_t generation`, a 4-byte `uint32_t slot_index`, plus 4 bytes of alignment padding. |
| `result_bool` | 3 | `uint8_t progress; bool value; bool success;` |
| `result_data` | 16 | `Type *value; uint8_t progress; bool success;` |
| `result_node` | 16 | `node *value; uint8_t progress; bool success;` |
| `result_double` | 16 | `double value; uint8_t progress; bool success;` |
| `path_key` | 16 | `uint8_t *nodePath; size_t length;` |

The headers do not default-initialize members in `CKtree256_extC.h`. Use `{}` in C++ or `{0}` in C for locally declared objects. The library returns initialized result fields. The archive is not a stable ABI across compilers, architectures or layouts; rebuild for another target rather than reusing the MinGW archive.

## Data and path contract

- A `path_key` is a byte span `nodePath[0 .. length-1]`, not a NUL-terminated string. The caller keeps the bytes readable for the whole call.
- `nodePath == NULL && length == 0` is the root. `NULL` with a positive length is invalid. Any byte value, including `0x00`, is allowed inside the span.
- The tree copies the **target** bytes passed to `link_node`; other path arguments are only read during the call.
- A stored `Type*` is non-owning. `put_data` requires a non-NULL pointer but does not take ownership. A later `put_data` at the same key replaces the old pointer without freeing or copying the object. `erase_data` clears the stored pointer only. `free_nodeTree` and `destroy_tree` free tree nodes and copied paths, never the caller's data.
- `get_data` succeeds with `value == NULL` when the node exists with no data; a missing node also returns `value == NULL` under `success == true`, so the two cases are not distinguishable in extC.

## Handles and registry lifecycle

`TreeHandle_large` is passed by value. `generation` must be non-zero, and valid `slot_index` values are `1..capacity`; the slot at index 0 is not used. Handles come only from `new_tree`. Do not synthesize one or treat it as a persisted identifier: the generation is only meaningful in this process.

```c
bool init(size_t max_tree_size);
TreeHandle_large new_tree(size_t HVcache_size, bool auto_cache_eviction,
                          bool speedUp_with_fast_stack, bool print_debug_info);
bool destroy_tree(TreeHandle_large tree);
size_t live_tree_count(void);
size_t get_capacity(void);
```

- **`init(max_tree_size)`** (default 65535 in the `.hpp`) is the one-time setup of the process-global registry. Valid capacity is `1..UINT32_MAX-1`. On the first success it allocates slots `1..max_tree_size` and a free-index stack; allocation and initialization are completed before state becomes initialized. It returns false on an invalid capacity or allocation failure and leaves the registry retryable. Once initialized, a valid later call returns true without resizing; a different valid capacity is ignored. There is no reset/resize API and the registry outlives all trees.
- **`new_tree(...)`** returns a zero handle (`{0,0}`) on failure. If no `init` has succeeded it first performs `init(65535)`. If all tree slots are live it returns zero. On success it pops one index, advances that slot's generation (skipping zero), constructs a `Tree256`, and returns `{generation, index}`. A constructor/allocation exception is caught; the slot, stack and live count remain unchanged. `HVcache_size` is passed to Tree256, which clamps it to at least `HVcache_minSize` (255). The `.hpp` defaults are `(255, false, true, false)`: the extC construction default for `speedUp_with_fast_stack` is **true**, while the direct C++ `Tree256` constructor default is **false**. `print_debug_info` enables diagnostic output.
- **`destroy_tree(tree)`** validates the handle under the registry mutex and returns false for zero/malformed, stale, already-destroyed or out-of-range handles. A matching live slot is detached; its generation is advanced on next use and its index is pushed back unless the generation is already `UINT64_MAX`. Its `Tree256` destructor runs outside the registry mutex. Destruction recursively removes nodes, copied paths and cache state and stops the worker thread if present; it never frees user data pointers and leaves the registry capacity/initialized state unchanged. A destroyed handle can still pass the basic shape check but fails the live generation check, so its next wrapper result has `progress == 1`.
- **`live_tree_count()`** returns the current live count; **`get_capacity()`** returns the configured maximum number of live trees (0 before successful `init`). Neither is the per-tree HVcache size. Both take the registry lock.

The registry uses slot reuse and generations to reject old handles. A generation value of `UINT64_MAX` is retired rather than wrapped to zero. The index space is finite and the registry is process-wide; there is no multi-process handle or stable node handle.

## Result structs and error semantics

All operation wrappers below (from `createChildren` through `is_backThread_alive`, including the C++-only `get_linkNode`) return a `result_*` object instead of throwing. Fields:

- `progress == 0`: basic handle-shape validation failed. This includes an invalid/zero `slot_index` or zero generation, or a nonzero index beyond the registry capacity (capacity is zero before initialization). No lock-protected slot lookup was attempted.
- `progress == 1`: the handle shape passed, but the registry is not initialized, the slot has no live tree, or its generation does not match. This is the value for a stale/destroyed handle or a reused slot.
- `progress == 2`: the slot check passed and the underlying `Tree256` method was reached.
- `success == true`: that method was reached and returned normally. You must then read `value`: `false`, `NULL` or `0.0` can be a valid result.
- `success == false`: the method was not reached, or an ordinary C++ exception was caught after it was reached (`progress == 2` in the latter case). The wrapper returns default fields: `value` false for `result_bool`, NULL for `result_data`/`result_node`, NaN for `result_double`; `success` false. Read `value` only when `success` is true.
- `progress` and `success` are per-call diagnostics only. They are not stored and do not replace checking `value`.

Every handle-based wrapper acquires the **single process-wide registry mutex** before checking the slot and holds it through the underlying Tree256 call. Calls on different trees are therefore serialized in extC. `destroy_tree` releases that lock before running the tree destructor. `Tree256` in turn holds its per-instance `privateMutex` for a call. `init`, `new_tree`, `destroy_tree`, `live_tree_count` and `get_capacity` take the registry lock but do not return `result_*`.

Ordinary exceptions from the protected lookup/call area are caught inside each result wrapper. This does not turn fatal signals or stack overflow into result codes, and `new_tree`/`init` catch allocation errors to report failure values. There is no detailed error code (for example, allocation failure and invalid input can both show up as `value == false`).

## Function reference

```c
result_bool createChildren(TreeHandle_large tree, path_key key);
result_bool put_data(TreeHandle_large tree, path_key key, Type* dataGP);
result_data get_data(TreeHandle_large tree, path_key key);
result_bool erase_data(TreeHandle_large tree, path_key key);
result_bool link_node(TreeHandle_large tree, path_key dst_key, path_key link_key);
result_data get_linkData(TreeHandle_large tree, path_key key, size_t jump_times);
result_bool free_nodeTree(TreeHandle_large tree, path_key key);
result_bool cache_eviction(TreeHandle_large tree, bool sweep,
                           bool hit_downGrade, uint8_t penalty_value);
result_double cache_hit_rate(TreeHandle_large tree);
result_bool is_backThread_alive(TreeHandle_large tree);
result_node get_linkNode(TreeHandle_large tree, path_key key); /* C++ only */
```

The `.hpp` defaults are: `get_linkData(..., jump_times=1)` and `cache_eviction(..., false, false, 8u)`. The `.h` caller writes all arguments, for example `get_linkData(t, k, 1)` and `cache_eviction(t, false, false, 8u)`.

- **`createChildren(tree, key)`**: `key` must address an existing node (root is the empty span). Allocates a 256-null-pointer child array if absent and returns `value == true`; if it already exists it does nothing and still returns true. Missing node or allocation failure returns false. It does not create intermediate nodes.
- **`put_data(tree, key, dataGP)`**: rejects `dataGP == NULL` (value false). Otherwise creates missing intermediate nodes (the empty key writes the root) and stores the non-owning pointer. Returns value true when stored. Overwriting does not free the old object. Allocation failure is reported as caught exception (`success == false`), not as a completed value=false call; there is no strong rollback guarantee for partially created ancestors.
- **`get_data(tree, key)`**: returns the stored pointer, or NULL for a missing node or node without data. Empty key addresses root. The returned pointer is borrowed.
- **`erase_data(tree, key)`**: clears the stored data pointer of an existing node and returns value true (including when it was already NULL); a missing node returns false. It never prunes nodes or links.
- **`link_node(tree, dst_key, link_key)`**: both source and target nodes must exist now. Copies the target byte path (caller may overwrite its buffer after returning) and attaches it to the source; replacing an existing link frees that old copy. Missing nodes, invalid arguments or allocation failure return value false. The target is not pinned; if it is later freed the link becomes unresolved. A copied path has no revision or content hash: if a new node later occupies the same path, the old link resolves to it.
- **`get_linkNode(tree, key)`** (C++ only): resolves one link from the existing source and returns `result_node.value` as a borrowed raw node pointer; null when there is no link, the target is missing, or the source is missing. It increments the target hit count (and link-jump statistics); repeated hits may admit the target to the cache. The pointer is invalid after that target is freed or the owning `Tree256` is destroyed. There is no nodeHandle or public pin operation. It intentionally has no C symbol in this revision.
- **`get_linkData(tree, key, jump_times)`**: starts at `key`; with `jump_times == 0` returns the source node's data directly, otherwise follows exactly that many links and returns data at the final node. Returns NULL if any node/link is missing or terminal data is absent. Each followed link updates cache statistics. Cost is linear in `jump_times`.
- **`free_nodeTree(tree, key)`**: requires an existing non-root node; frees the whole subtree, copied external paths and related cache state, but never data pointers. Value true for a removed leaf/subtree; false for the root, a missing node or an invalid path. Recursive: deep subtrees risk stack overflow. Other surviving links pointing into the subtree stop resolving.
- **`cache_eviction(tree, sweep, hit_downGrade, penalty_value)`**: manual cache maintenance. If the tree was constructed with `auto_cache_eviction == true`, it does nothing and returns value false. Otherwise: `hit_downGrade` scales every live hit count by 0.8 with integer truncation; `sweep` evicts entries whose resulting count is at most 15; if `sweep` removed none and the table is full, it evicts the single least-hit entry. Each evicted entry's count is reduced by `penalty_value` with floor zero. Value true iff at least one entry was evicted. The function also repairs malformed alive/pointer slots; such repair does not update `cache_usedSlots` (known limitation).
- **`cache_hit_rate(tree)`**: returns `cacheHit_timesCount / linkJump_timesCount` as a double in [0,1], or 0.0 when no link jump has occurred. This is cumulative since construction, not a recent-window rate.
- **`is_backThread_alive(tree)`**: wraps `Tree256::get_backThread_alive()`, which is true only when `auto_cache_eviction` was enabled and `backThread_failed` is false. It is a status flag, not an operating-system liveness check; it does not say whether the worker is keeping up. With automatic eviction off the value is false.

## Minimal C example

```c
#include "CKtree256_extC.h"

int main(void) {
    if (!init(8)) { return 1; }
    TreeHandle_large tree = new_tree(255, false, true, false);
    if (tree.generation == 0) { return 2; }

    uint8_t bytes[] = { 'a', 0x00, 'b' };
    path_key key = { bytes, sizeof bytes };
    int payload = 42;
    result_bool stored = put_data(tree, key, &payload);
    if (!stored.success || !stored.value) { destroy_tree(tree); return 3; }

    result_data got = get_data(tree, key);
    if (!got.success || got.value != &payload) { destroy_tree(tree); return 4; }
    return destroy_tree(tree) ? 0 : 5;
}
```

This example follows the explicit-argument `CKtree256_extC.h`. The `.hpp` would allow `new_tree()` and `init()` without arguments. The C source compiles as C11; the resulting object links with the C++ driver because the archive contains C++ code.

## Boundary checklist before using extC

- No persistence: the registry and handles are process-local, and no serialization exists. A path is a tree coordinate, not a persistent identifier across node deletion/reuse.
- No stable node handle or pin operation; `get_linkNode` is borrowed and C++-only. `nodeHandle` is only reserved.
- All trees share the extC registry lock, so one long-running call blocks unrelated trees at this facade. The C++ class directly has only its per-instance lock.
- The registry cannot be reset or resized. `init` is not a per-call operation and `destroy_tree` does not reset it.
- Error reporting is coarse (`result.success/value/progress`), not a typed status enum. Allocation failures in C++ API entries can throw `std::bad_alloc`.
- Cache policies are experimental. Hit rate is cumulative. `cache_usedSlots` accounting during malformed-slot repair is not consistent yet.
- Tested on 2026-12-23: C11 and C++20 strict header syntax, and temporary C/C++ consumers against the archive covering the wrappers and lifecycle. ASan, TSAN and 32-bit/MSVC ABIs were not tested. Tests are not checked in.

#ifndef CKTREE256_EXTC_H
#define CKTREE256_EXTC_H

/*
 * CKtree256 extC - explicit-argument public header for libCKtree256_extC.a
 *
 * This is the C-first companion to CKtree256_extC.hpp. It uses no default
 * arguments, no default-member-initializer macros and does not include
 * <math.h>: pass every argument explicitly. The declarations below match the
 * ABI of lib_extC.cpp and lib/libCKtree256_extC.a. The header is intended for
 * C11 and C++17 (or later). Do not include this header and
 * CKtree256_extC.hpp in the same translation unit.
 *
 * The .hpp defaults are written out explicitly here:
 *   init()             -> init(65535)
 *   new_tree()         -> new_tree(255, false, true, false)
 *   get_linkData(t,k)  -> get_linkData(t, k, 1)
 *   cache_eviction(t)  -> cache_eviction(t, false, false, 8u)
 *
 * The structs in this header have no default member initializers. Zero-
 * initialize a caller-owned object with {} or {0}; result-returning functions
 * fill in the fields they return. The shipped library was built with
 * MinGW-w64 x86-64 GCC 14.2.0. Each handle contains an 8-byte generation,
 * a 4-byte slot index, and alignment padding: sizeof(TreeHandle_large) ==
 * sizeof(nodeHandle) == 16. Rebuild and test the library for another target;
 * do not mix caller and library ABIs.
 *
 * Contract summary:
 *   - A path_key is a byte span nodePath[0..length-1], not a C string.
 *     nodePath == NULL with length == 0 addresses the root. NULL with a
 *     positive length is invalid. 0x00 is an ordinary path byte. The caller
 *     must keep the nodePath storage readable for the duration of the call.
 *   - A TreeHandle_large is a value returned by new_tree(). A zero handle is
 *     invalid. destroy_tree() invalidates the handle; a reused slot receives
 *     a new generation, so a stale handle is rejected.
 *   - put_data() does not take ownership of dataGP. The tree neither frees nor
 *     copies the pointed-to object. Keep it alive while it is stored; a later
 *     put_data() replaces the old pointer without freeing it.
 *   - get_linkNode() returns a borrowed raw pointer to an internal node, not a
 *     stable handle or an owning pointer. Use it only while that target node
 *     remains alive; free_nodeTree(), destroy_tree() or destroying the owning
 *     Tree256 can invalidate it. It is temporarily callable from C++ only.
 *   - All handle-based wrappers share one process-wide registry mutex, so extC
 *     calls on different trees are serialized. Each Tree256 also has its own
 *     private mutex. See CKtree256_extC.hpp and docs/threading_design_notes.md
 *     for the locking and lifetime details.
 *
 * Result structs:
 *   result_bool, result_data, result_node and result_double are returned by the
 *   operation wrappers, from createChildren through is_backThread_alive.
 *     progress: 0 = the basic handle shape was rejected;
 *               1 = the shape passed, but the registry/slot/live-generation
 *                   check failed (or the registry is not initialized);
 *               2 = the slot was validated and the Tree256 method was reached.
 *     success : true only if the Tree256 method was reached and returned
 *               normally. value is then its return value and may still be
 *               false, NULL or 0.0. A caught C++ exception leaves success false.
 *     value   : the library initializes it to false, NULL or NaN according to
 *               the result type. Read it only when success is true.
 *   progress and success are per-call diagnostics. success does not mean that
 *   value is true; read both, and check progress to distinguish an invalid or
 *   stale handle from a rejected operation.
 */

#include <stddef.h>
#include <stdint.h>
#ifndef __cplusplus
#include <stdbool.h>
#endif

/* The user-data type stored through Type* pointers. It is an alias of void. */
typedef void Type;

#ifdef __cplusplus
namespace CKtree { struct treeNode; }
/* Opaque to C++; only a result_node carries this borrowed pointer. */
typedef CKtree::treeNode node;
#else
typedef struct CKtree256_treeNode node; /* opaque */
#endif

/*
 * A table handle: generation is a non-zero epoch and slot_index is a 1-based
 * index in [1, registry capacity]. The fields are managed by new_tree(); do not
 * construct, edit or serialize a handle as a durable identifier. On x86-64
 * the struct is padded: sizeof(TreeHandle_large) == 16.
 */
typedef struct TreeHandle_large
{
    uint64_t generation;
    uint32_t slot_index;
} TreeHandle_large;

/* Reserved node-handle layout. No extC function currently accepts or returns it. */
typedef struct nodeHandle
{
    uint64_t generation;
    uint32_t slot_index;
} nodeHandle;

/*
 * Result of a wrapper for a Tree256 method returning bool.
 * progress: 0 = bad handle shape; 1 = stale/bad slot or uninitialized registry;
 * 2 = underlying method reached. success: the method returned normally.
 * value is the method result and is meaningful only when success is true.
 */
typedef struct result_bool
{
    uint8_t progress;
    bool value;
    bool success;
} result_bool;

/* Result of a wrapper for a method returning Type* (void*) or NULL. */
typedef struct result_data
{
    Type* value;
    uint8_t progress;
    bool success;
} result_data;

/* Result of cache_hit_rate(). value is initialized to NaN by the library. */
typedef struct result_double
{
    double value;
    uint8_t progress;
    bool success;
} result_double;

/* Result of get_linkNode(). value is a borrowed raw node pointer, not an owned pointer. */
typedef struct result_node
{
    node* value;
    uint8_t progress;
    bool success;
} result_node;

/* A byte span. nodePath == NULL with length == 0 is the root path. */
typedef struct path_key
{
    uint8_t* nodePath;
    size_t length;
} path_key;

#ifdef __cplusplus
extern "C" {
#endif

/* Mirrors CKtree::children_size == 256 (the width of one child array). */
extern const size_t children_size;
/* Mirrors CKtree::HVcache_minSize == 0xff (minimum cache slot count). */
extern const size_t HVcache_minSize;
/* Mirrors CKtree::minCounts_move2cache == 0x0f (admission/sweep threshold). */
extern const uint32_t minCounts_move2cache;

/*
 * Initialize the process-local tree-handle registry.
 * max_tree_size is the registry capacity, valid in [1, UINT32_MAX - 1].
 * The first successful call allocates slots [1, max_tree_size] and their
 * free-index stack and returns true. A later call returns true without
 * resizing when its argument is valid; the original capacity is kept.
 * A failed call returns false and leaves the registry retryable. The registry
 * cannot be resized or reset in this revision and lasts for the process.
 * new_tree() calls init(65535) automatically if initialization has not yet
 * succeeded.
 */
bool init(size_t max_tree_size);

/*
 * Create a Tree256 and return its handle; return a zero handle on failure.
 * If the registry is not initialized, this first uses the default capacity of
 * 65535. The arguments initialize the Tree256: HVcache_size is clamped to at
 * least HVcache_minSize (255), auto_cache_eviction=true starts a background
 * eviction thread, speedUp_with_fast_stack toggles the free-slot index stack
 * and self-cache shortcut, and print_debug_info enables diagnostic output.
 * Constructing a tree may allocate a large HVcache_size; allocation failure
 * returns a zero handle and leaves the registry slot reusable and live count
 * unchanged. A successful handle is a value: generation is non-zero, and a
 * destroyed slot has its generation advanced before reuse.
 */
TreeHandle_large new_tree(size_t HVcache_size,
                          bool auto_cache_eviction,
                          bool speedUp_with_fast_stack,
                          bool print_debug_info);

/*
 * Destroy the Tree256 identified by a live handle.
 * Returns true if the handle matched a live slot; returns false for a zero,
 * malformed, stale or already-destroyed handle. Matching detaches the slot,
 * invalidates its handle, makes its index reusable with a new generation and
 * destroys the tree (remaining nodes, copied link paths and cache state) while
 * data pointers previously passed to put_data() are not freed. The registry
 * stays initialized and keeps its capacity even after the last tree is gone.
 */
bool destroy_tree(TreeHandle_large tree);

/* Current number of live trees; returns 0 before a successful init(). */
size_t live_tree_count(void);

/*
 * Configured registry capacity; returns 0 before a successful init().
 * This is the maximum number of live trees, not the current count and not a
 * Tree256 cache size.
 */
size_t get_capacity(void);

/*
 * Create the nullptr-filled children-node-pointer array for an existing node.
 * key must address an existing node (the root is the null/zero-length key).
 * value is true if the array exists after the call, including when it already
 * existed; value is false if the node was not found or the allocation failed.
 * It does not create intermediate nodes. Underlying method: createChildren.
 */
result_bool createChildren(TreeHandle_large tree, path_key key);

/*
 * Ensure key exists (creating missing intermediate nodes) and store dataGP at
 * that node. dataGP must be non-NULL. dataGP is a non-owning pointer: the tree
 * does not delete old or new data. A later put_data on the same key overwrites
 * the old pointer without freeing it; keep the pointed-to object alive while
 * it is stored. value is true on success. A NULL dataGP returns value false.
 */
result_bool put_data(TreeHandle_large tree, path_key key, Type* dataGP);

/*
 * Return the data pointer stored at key, or NULL if the node does not exist or
 * stores no data. The two NULL cases are indistinguishable. A zero-length key
 * addresses the root. value is a borrowed pointer; the tree never owns it.
 */
result_data get_data(TreeHandle_large tree, path_key key);

/*
 * Clear the data pointer stored at an existing node and return value=true.
 * A zero-length key addresses the root. value=false if the node does not exist.
 * erase_data neither frees the old data nor prunes nodes or links.
 */
result_bool erase_data(TreeHandle_large tree, path_key key);

/*
 * Link the existing source node dst_key to the existing target link_key.
 * The target is copied from link_key.nodePath/link_key.length for a later
 * path-based lookup; the caller may reuse its buffer after the call. A later
 * link_node on the same source replaces its link path. Missing source or
 * target nodes, invalid paths and allocation failure give value=false. This
 * does not pin the target: freeing it leaves the link unresolved.
 */
result_bool link_node(TreeHandle_large tree, path_key dst_key, path_key link_key);

/*
 * Follow jump_times links starting from key and return the data at the last
 * node. jump_times==0 returns the source node data directly. value is NULL if
 * the starting node is missing, a link is missing/unresolved, or the final
 * node stores no data. Each link resolution updates cache hit statistics. If
 * jump_times is large the loop is linear in jump_times.
 */
result_data get_linkData(TreeHandle_large tree, path_key key, size_t jump_times);

/*
 * Free the subtree rooted at an existing non-root node. value is true if the
 * subtree was removed, including for a leaf; value is false for a missing
 * node, the root, or invalid input. Descendants are freed recursively, their
 * copied link paths and cache entries are removed, but data pointers are never
 * freed. Deep trees can exhaust the call stack. Links from other nodes to a
 * freed subtree become unresolved.
 */
result_bool free_nodeTree(TreeHandle_large tree, path_key key);

/*
 * Manually inspect/evict LRU-less experimental cache entries; allowed only
 * when auto_cache_eviction is false (otherwise value is false and no work is
 * done). hit_downGrade=true first scales every live hit count by 0.8; sweep=true
 * then evicts entries whose count is at most minCounts_move2cache after that
 * downgrade. If sweep removed nothing and the cache is full, the least-hit
 * entry is evicted. Each evicted entry has penalty_value subtracted from its
 * hit count (floor 0). value=true if at least one entry was evicted.
 */
result_bool cache_eviction(TreeHandle_large tree,
                           bool sweep,
                           bool hit_downGrade,
                           uint8_t penalty_value);

/*
 * Return the cumulative cache hit ratio in [0, 1] (not a percentage):
 * cache hits divided by link jumps since construction. It returns 0.0 when no
 * link jump has been recorded. On a wrapper failure value is NaN and success
 * is false.
 */
result_double cache_hit_rate(TreeHandle_large tree);

/*
 * Return Tree256::get_backThread_alive(): value is true only when
 * auto_cache_eviction was enabled and the background worker has not recorded
 * a failure; otherwise false. This is a status flag, not an OS thread-liveness
 * check. value does not imply that automatic eviction is keeping up with load.
 */
result_bool is_backThread_alive(TreeHandle_large tree);

#ifdef __cplusplus
}
#endif

#ifdef __cplusplus
/*
 * Return the node linked from key, or NULL if no link exists or it cannot be
 * resolved. Temporarily C++-only: get_linkNode() has no extern "C" definition
 * in this revision, so C callers cannot call it. The result value is a borrowed
 * raw node pointer, not a nodeHandle. It is invalid once that node is freed or
 * the owning Tree256 is destroyed; do not keep it across such operations.
 * Resolving a link counts a hit on the target and may promote it to the cache.
 */
result_node get_linkNode(TreeHandle_large tree, path_key key);
#endif

#endif /* CKTREE256_EXTC_H */

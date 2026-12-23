#ifndef CKTREE256_EXTC_HPP
#define CKTREE256_EXTC_HPP

/*
 * CKtree256 -- extC facade for the main-branch Tree256.
 *
 * Public header of the extC static library. Use this header and link
 * libCKtree256_extC.a. The library implementation is the generated
 * CKtree256_extC.cpp snapshot of main's classBasic.cpp + libs/_stack.h.cpp
 * + lib_extC.cpp.
 *
 * Generated on 2026-12-23 from:
 *   classBasic.cpp      SHA256 b7965cb8cfc575746e8995b365e03c024eacdf7876370f558fd9d3e9344d051f
 *   libs/_stack.h.cpp   SHA256 633f28f75e751e715ad87fe89ed6928279054a40ead31e7e2d3a6858d9be1462
 *   lib_extC.cpp        SHA256 b583e3228bd2f98e0325b12d681351b2e78d26735aac40b0796118a0f30d8368
 * Regenerate this split after changing the development sources.
 *
 * Design status: pre-alpha. The API and ABI will change; do not use in production.
 * C and C++ callers may include this header. All exported symbols have C linkage
 * except get_linkNode(), which is temporarily C++-only (see after the extern block).
 * Default arguments are a C++ convenience; C callers pass every argument.
 *
 * Calling contract:
 *   - A path_key is a byte span: nodePath[0 .. length-1]. It is not a C string.
 *     nodePath == NULL with length == 0 means the root. NULL with length > 0 is
 *     invalid. 0x00 is an ordinary path byte.
 *   - A TreeHandle_large is a value (slot_index + generation) from new_tree().
 *     destroy_tree() invalidates it; a reused slot gets a new generation, so stale
 *     handles are rejected. A zero generation or slot_index == 0 is invalid.
 *   - put_data() does not take ownership of dataGP. The tree never frees data or
 *     old pointers; keep the pointed-to object alive while it is stored.
 *   - get_linkNode() returns a borrowed raw node pointer, not a stable handle.
 *     It is invalid once the target node is freed or the owning Tree256 is
 *     destroyed. nodeHandle is a reserved placeholder that no function in this
 *     version accepts or returns.
 *   - The exported handle-based functions share one process-wide registry mutex,
 *     so calls on different trees are serialized while inside the wrapper. A
 *     Tree256 instance also has its own internal mutex. Destroying a tree is safe
 *     with respect to those wrappers; a get_linkNode() pointer is still transient.
 *
 * Result structs:
 *   result_bool, result_data, result_node and result_double are used by the
 *   operation wrappers (createChildren through is_backThread_alive).
 *     progress : 0 = basic handle shape rejected;
 *                1 = shape accepted, but registry/slot/live-generation check failed;
 *                2 = slot check passed and the underlying Tree256 method was reached.
 *     success  : true only when the underlying method was reached and returned
 *                normally. value is then that method's return value; it may still
 *                be false / NULL / 0.0. A caught C++ exception leaves success=false
 *                and value at its default.
 *     value    : default is false for result_bool, NULL for result_data/result_node,
 *                and NaN for result_double. Read value only when success is true.
 *   progress and success are per-call diagnostics, not persisted state.
 */

#include <stddef.h>
#include <stdint.h>
#include <math.h>
#ifndef __cplusplus
#include <stdbool.h>
#endif

#ifdef __cplusplus
#define CKTREE256_EXTC_INIT(...) = __VA_ARGS__
#define CKTREE256_EXTC_DEFAULT(...) = __VA_ARGS__
#else
#define CKTREE256_EXTC_INIT(...)
#define CKTREE256_EXTC_DEFAULT(...)
#endif

typedef void Type;

#ifdef __cplusplus
namespace CKtree { struct treeNode; }
typedef CKtree::treeNode node;
#else
typedef struct CKtree256_treeNode node; /* opaque */
#endif

/*
 * A handle has an 8-byte generation and a 4-byte slot index. On x86-64 the
 * struct is 16 bytes with alignment padding. Valid slot indices are
 * 1..capacity; generation 0 is invalid.
 */
typedef struct TreeHandle_large
{
    uint64_t generation CKTREE256_EXTC_INIT(0);
    uint32_t slot_index CKTREE256_EXTC_INIT(0);
} TreeHandle_large;

/* Reserved node-handle layout. No extC function in this version uses it. */
typedef struct nodeHandle
{
    uint64_t generation CKTREE256_EXTC_INIT(0);
    uint32_t slot_index CKTREE256_EXTC_INIT(0);
} nodeHandle;

/* Result of a handle-based operation whose underlying return type is bool. */
typedef struct result_bool
{
    uint8_t progress CKTREE256_EXTC_INIT(0);
    bool value CKTREE256_EXTC_INIT(false);
    bool success CKTREE256_EXTC_INIT(false);
} result_bool;

/* Result of an operation whose underlying return type is Type* (void*). */
typedef struct result_data
{
    Type* value CKTREE256_EXTC_INIT(0);
    uint8_t progress CKTREE256_EXTC_INIT(0);
    bool success CKTREE256_EXTC_INIT(false);
} result_data;

/* Result of cache_hit_rate(); default value is NaN until the method succeeds. */
typedef struct result_double
{
    double value CKTREE256_EXTC_INIT((double)NAN);
    uint8_t progress CKTREE256_EXTC_INIT(0);
    bool success CKTREE256_EXTC_INIT(false);
} result_double;

/* Result of get_linkNode(); value is a borrowed raw node pointer. */
typedef struct result_node
{
    node* value CKTREE256_EXTC_INIT(0);
    uint8_t progress CKTREE256_EXTC_INIT(0);
    bool success CKTREE256_EXTC_INIT(false);
} result_node;

/* A byte span. nodePath==NULL && length==0 is the root path. */
typedef struct path_key
{
    uint8_t* nodePath;
    size_t length;
} path_key;

#ifdef __cplusplus
extern "C" {
#endif

/* Mirrors CKtree::children_size (256). */
extern const size_t children_size;
/* Mirrors CKtree::HVcache_minSize (0xff). */
extern const size_t HVcache_minSize;
/* Mirrors CKtree::minCounts_move2cache (0x0f). */
extern const uint32_t minCounts_move2cache;

/*
    input-- max_tree_size: capacity of the process-global tree-handle registry.
    output-- true if the registry is usable; false for an invalid capacity or allocation failure.
    do what-- the first successful call allocates slots [1, max_tree_size] and their free-index stack.
    tips-- valid capacity is 1..UINT32_MAX-1;
        -- after success this is idempotent: later calls return true and do NOT resize;
        -- a failed call leaves the registry uninitialized so the caller may retry;
        -- new_tree() auto-calls init(65535) when no successful init has happened yet.
*/
bool init(size_t max_tree_size CKTREE256_EXTC_DEFAULT(65535));

/*
    input-- constructor arguments for a new CKtree::Tree256:
             HVcache_size, auto_cache_eviction, speedUp_with_fast_stack, print_debug_info.
    output-- a TreeHandle_large on success; generation=0 and slot_index=0 on failure.
    do what-- initialize the registry if needed, take one free slot and construct a Tree256 in it.
    tips-- auto_cache_eviction=true also starts that tree's background eviction thread;
        -- a failed construction leaves the free-index stack and live count unchanged;
        -- destroyed handles are rejected later by the slot generation check;
        -- new_tree() with no earlier init() fixes the registry capacity at the default 65535;
        -- HVcache_size below HVcache_minSize is clamped by Tree256.
*/
TreeHandle_large new_tree(size_t HVcache_size CKTREE256_EXTC_DEFAULT(255),
                          bool auto_cache_eviction CKTREE256_EXTC_DEFAULT(false),
                          bool speedUp_with_fast_stack CKTREE256_EXTC_DEFAULT(true),
                          bool print_debug_info CKTREE256_EXTC_DEFAULT(false));

/*
    input-- tree: handle returned by new_tree().
    output-- true if the live handle matched and its Tree256 was destroyed; false otherwise.
    do what-- detach the matching live slot, release its index for reuse, and destroy the Tree256
              outside the registry mutex.
    tips-- destroys remaining subtrees, copied external paths and cache state; data pointers
            supplied to put_data() are not freed;
        -- duplicate, destroyed, malformed or stale handles return false and do not touch a newer occupant;
        -- registry capacity and initialized state remain; destroying the last tree does not reset registry.
*/
bool destroy_tree(TreeHandle_large tree);

/*
    input-- none.
    output-- current number of live trees in the registry; 0 before a successful init().
    do what-- read the registry live count under its mutex.
*/
size_t live_tree_count(void);

/*
    input-- none.
    output-- configured registry capacity; 0 before a successful init().
    do what-- read the registry capacity under its mutex.
    tips-- this is the maximum number of live trees, not the current count or the Tree256 HVcache size.
*/
size_t get_capacity(void);

/*
    input-- tree: live handle; key: path of node (must exist), length of key.nodePath.
    output-- result_bool; value is true if success, false if not.
    do what-- create a children-node-pointer array with nullptr-filled and mount it to the node.
    tips-- if the node already points to a children-node-pointer array, it will do nothing and return true;
        -- the public API of the private func _create_childrenArray();
        -- hold private lock in Tree256;
        -- extC: success only says the wrapper reached and returned from Tree256; read value for the result.
*/
result_bool createChildren(TreeHandle_large tree, path_key key);

/*
    input-- tree: live handle; key: path of node, length of key.nodePath; dataGP: the global pointer of data.
    output-- result_bool; value is true if success, false if args invalid or mount failed.
    do what-- ensure the path exists, then write dataGP into the target node.
    tips-- dataGP is a non-owning pointer; the tree does not delete old/new data;
        -- the data must be maintained by the owner;
        -- a later put_data on the same path overwrites the old pointer without freeing it;
        -- hold private lock in Tree256;
        -- extC: success only says the wrapper reached and returned from Tree256; read value for the result.
*/
result_bool put_data(TreeHandle_large tree, path_key key, Type* dataGP);

/*
    input-- tree: live handle; key: path of node, length of key.nodePath.
    output-- result_data; value is the pointer of the data if it exists, or nullptr.
    do what-- get the data of the node if it exists.
    tips-- if the length == 0, return the data of the root node;
        -- hold private lock in Tree256;
        -- extC: success=false with value=nullptr means the call was not reached; success=true and
           value=nullptr means the underlying method returned nullptr.
*/
result_data get_data(TreeHandle_large tree, path_key key);

/*
    input-- tree: live handle; key: path of node, length of key.nodePath.
    output-- result_bool; value is true if success, false if args invalid or erase failed.
    do what-- erase the data of the node if it exists.
    tips-- if the length == 0, erase the data of the root node;
        -- hold private lock in Tree256;
        -- extC: success only says the wrapper reached and returned from Tree256; read value for the result.
*/
result_bool erase_data(TreeHandle_large tree, path_key key);

/*
    input-- tree: live handle; dst_key: path of the source node; link_key: path of the node to link to.
             Both path_key.length fields are the corresponding byte lengths.
    output-- result_bool; value is true if success, false if args invalid or link failed.
    do what-- link a node to another node.
    tips-- the dst and target nodes must exist;
        -- a later link_node on the same node overwrites the old pointer with freeing it;
        -- hold private lock in Tree256;
        -- extC: dst_key is the source/from path (dst_nodePathP in Tree256); link_key is the target path;
           success only says the wrapper reached and returned from Tree256; read value for the result.
*/
result_bool link_node(TreeHandle_large tree, path_key dst_key, path_key link_key);

/*
    input-- tree: live handle; key: path of node, length of key.nodePath; jump_times: times to jump.
    output-- result_data; value is the pointer of the data (or nullptr).
    do what-- jump jump_times by the links, and get the data from the last node if it exists.
    tips-- if the jump times from input is 0, return the data of the node from input if it exists;
        -- hold private lock in Tree256;
        -- extC: success only says the wrapper reached and returned from Tree256; read value for the result.
*/
result_data get_linkData(TreeHandle_large tree, path_key key, size_t jump_times CKTREE256_EXTC_DEFAULT(1));

/*
    input-- tree: live handle; key: path of node, length of key.nodePath.
    output-- result_bool; value is true if success, false if args invalid or free failed.
    do what-- free the node tree.
    tips-- if a node has no children-node-pointer array, will return true;
        -- release the node, its external path and its own cache slot; does not release datas;
        -- cant release from the root node;
        -- hold private lock in Tree256;
        -- extC: success only says the wrapper reached and returned from Tree256; read value for the result.
*/
result_bool free_nodeTree(TreeHandle_large tree, path_key key);

/*
    input-- tree: live handle; sweep and hit_downGrade choose the sweep/downgrade operations;
             penalty_value is the penalty applied to an evicted node's hit count.
    output-- result_bool; value is true if some nodes were evicted, or false.
    do what-- traverse the cache and decide whether to evict some nodes.
    tips-- the hit counts of nodes more than the minCount will not be evicted;
        -- if the auto cache eviction is on, cant cache eviction manually;
        -- if hit_downGrade is on, hit counts are multiplied by 0.8 (reduced by 20%) before comparing with the minCount;
        -- if the slots of cache is full and no nodes was evicted in first traversal, will evict the node
           with the least hit counts;
        -- if a node was evicted, the hit counts of it will sub the penalty value;
        -- if the alive state of a slot is false, the pointer of this slot will be set to nullptr;
        -- if the pointer of a slot is nullptr, the alive state of this slot will be set to false;
        -- hold private lock in Tree256;
        -- extC: with auto_cache_eviction enabled the underlying call returns false; the wrapper can still
           report success=true, value=false. Read value for whether eviction happened.
*/
result_bool cache_eviction(TreeHandle_large tree,
                           bool sweep CKTREE256_EXTC_DEFAULT(false),
                           bool hit_downGrade CKTREE256_EXTC_DEFAULT(false),
                           uint8_t penalty_value CKTREE256_EXTC_DEFAULT(8u));

/*
    input-- tree: live handle.
    output-- result_double; value is the hit rate of the cache.
    do what-- return the hit rate of the cache.
    tips-- if the link jump times is 0, return 0.0;
        -- hold private lock in Tree256;
        -- extC: value is a ratio (not a percentage); on wrapper failure value remains NaN.
*/
result_double cache_hit_rate(TreeHandle_large tree);

/*
    input-- tree: live handle.
    output-- result_bool; value is the alive state of the background thread.
    do what-- wrap Tree256::get_backThread_alive(), which currently returns true only when
              auto_cache_eviction is enabled and the worker has not recorded a failure; otherwise false.
    tips-- hold private lock in Tree256;
        -- extC: success only says the wrapper reached and returned from Tree256; read value for the result.
*/
result_bool is_backThread_alive(TreeHandle_large tree);

#ifdef __cplusplus
}
#endif

#ifdef __cplusplus
/*
    input-- tree: live handle; key: path of node, length of key.nodePath.
    output-- result_node; value is a pointer to a node if it exists, or nullptr.
    do what-- return the pointer of the node linked by the node from input if it exists and args valid.
    tips-- temporarily C++-only: get_linkNode() has no EC prefix yet and is not callable from C.
        -- find from cache at first when the node from input says the link node is in cache;
        -- a cache hit requires a live slot with the same generation recorded by the source node;
        -- if the slot was cleared, evicted or reused, clear the source record and find it by path;
        -- hold private lock in Tree256;
        -- extC: value is a borrowed raw node pointer with no stable-handle protection. It is not a nodeHandle.
           Keep it only while the target node remains alive; freeing that node or its tree invalidates it.
*/
result_node get_linkNode(TreeHandle_large tree, path_key key);
#endif

#ifdef __cplusplus
#undef CKTREE256_EXTC_INIT
#undef CKTREE256_EXTC_DEFAULT
#endif

#endif /* CKTREE256_EXTC_HPP */

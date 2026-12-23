/*
 * CKtree256 -- extC static-library implementation snapshot.
 *
 * Do not edit this generated library-format copy directly for development;
 * classBasic.cpp is the development source and is mirrored here together with
 * libs/_stack.h.cpp and lib_extC.cpp as of 2026-12-23.
 *
 * Build from this directory (or pass full paths):
 *   g++ -std=c++20 -O2 -Wall -Wextra -Wpedantic -Werror -c CKtree256_extC.cpp
 *   ar rcs libCKtree256_extC.a CKtree256_extC.o
 * Public declarations and usage contracts: CKtree256_extC.hpp.
 *
 * Changes from the source files:
 *   - the stack header is embedded in place of #include "libs/_stack.h.cpp";
 *   - extC public type/constant declarations live in CKtree256_extC.hpp;
 *   - extC default arguments are declared once in the header and removed from these definitions;
 *   - the two currently unused anonymous helpers are marked [[maybe_unused]];
 *   - get_linkNode() is temporarily kept with C++ linkage (without EC), so it is C++-only.
 */

#include "CKtree256_extC.hpp"

/* ===== classBasic.cpp (embedded snapshot; libs/_stack.h.cpp expanded) ===== */

# include <cstdint>
# include <cstring>
# include <cmath>
# include <algorithm>
# include <mutex>
# include <new>
# include <memory>
# include <thread>
# include <iostream>
# include <cstdio>
# include <atomic>
# include <condition_variable>

#include <cstdint>
#include <algorithm>



template <typename Tname>
struct nodeSL
{
    Tname data;
    nodeSL *lastNode = nullptr;
};

template <typename Tname>
struct resData_stack
{
    Tname data;
    bool isValid = false;
};

/*
    _ fast simple stack
*/
template <typename T>
class _stack
{
private:
    nodeSL<T> *top_nodeC = nullptr;
    nodeSL<T> *free_nodeC = nullptr;
    size_t stack_size = 0;

public:
    _stack() = default;
    _stack(const _stack &) = delete;

    // stack1 = stack2  ->  swap the data members
    _stack &operator=(_stack &src)
    {
        if (this == &src) {goto ret; }
        std::swap(top_nodeC, src.top_nodeC);
        std::swap(free_nodeC, src.free_nodeC);
        std::swap(stack_size, src.stack_size);
        ret: return *this;
    }

    bool isEmpty() {return top_nodeC == nullptr; }

    void push(T data)
    {
        if (free_nodeC == nullptr)
        {
            top_nodeC = new nodeSL<T>{data, top_nodeC};
            ++stack_size;
            return;
        }
        nodeSL<T> *new_node = free_nodeC;
        new_node->data = data;
        free_nodeC = new_node->lastNode;
        new_node->lastNode = top_nodeC;
        top_nodeC = new_node;
        ++stack_size;
    }

    resData_stack<T> pop()
    {
        resData_stack<T> res;
        if (isEmpty()) {return res; }
        res.data = top_nodeC->data;
        res.isValid = true;

        nodeSL<T> *node = top_nodeC;
        top_nodeC = node->lastNode;
        node->lastNode = free_nodeC;
        free_nodeC = node;
        --stack_size;
        return res;
    }

    resData_stack<T> top()
    {
        resData_stack<T> res;
        if (isEmpty()) {return res; }
        res.data = top_nodeC->data;
        res.isValid = true;
        return res;
    }

    bool search_if_inStack(T data)
    {
        nodeSL<T> *node = top_nodeC;
        while (node != nullptr)
        {
            if (node->data == data) {return true; }
            node = node->lastNode;
        }
        return false;
    }

    size_t get_stack_size() {return stack_size; }

    ~_stack()
    {
        while (!isEmpty())
        {
            nodeSL<T> *node = top_nodeC;
            top_nodeC = node->lastNode;
            delete node;
        }
        while (free_nodeC != nullptr)
        {
            nodeSL<T> *nodeF = free_nodeC;
            free_nodeC = nodeF->lastNode;
            delete nodeF;
        }
    }

};



namespace CKtree
{

    typedef void Type;
    typedef _Float16 float16_t;
    typedef float float32_t;
    typedef double float64_t;

    typedef std::chrono::_V2::steady_clock::time_point time_point;

    static const size_t children_size = 256;
    static const size_t HVcache_minSize = 0xff;
    static const uint32_t minCounts_move2cache = 0x0f; // just can while tha bigger than it
    static const uint32_t deadNum_32u = 0xdeadc01d;

    static std::atomic<size_t> _tree_IDG = 0;

    static uint32_t _nextCacheGeneration(uint32_t generation)
    {
        ++generation;
        return generation == 0 ? 1u : generation;
    }


    /**/
    struct node
    {
        node **childFP;
        node **parentNodeP;
    };

    /*
        the basic node of the tree;
        the status of the linkNode will be maintained at the next visit runtime;
    */
    struct treeNode
    {
        Type* dataP = nullptr; // data is from the user, so must be released by the user and the type ofit is user's responsibility
        treeNode **childFP = nullptr;
        //treeNode **parentNodeP = nullptr;
        size_t length_externaRelatedlLink_nodePath = 0; // nomal length of array
        uint8_t *externalRelatedLink_nodePathP = nullptr;
        uint32_t linkNode_cacheIndex = 0; // index ==0 -> nullptr(cached not), for the externalRelatedLink_node, too
        uint32_t linkNode_cacheGeneration = 0; // cache-slot generation this index referred to
        uint32_t hitCounts_4beJumped = 0; // how many times this node was hit as a jump target
        uint32_t self_cacheIndex = 0;
        bool has_externalLink = false;
        bool is_linkNode_targetCached = false; // for the externalRelatedLink_node
        bool self_in_cache = false;
        uint8_t __CKG_placeHolders[5] = {0xde, 0xad, 0xde, 0xfe, 0xed};
    };

    /*
        the node tha try to save memory;
        has nothing except points of the parent and children;
        cant put the node to the cache;
    */
    struct nullNode : public node
    {
        treeNode **childFP = nullptr;
        treeNode **parentNodeP = nullptr;
    };

    struct resData_32u
    {
        uint32_t value32u = deadNum_32u;
        bool is_valid = false;
        bool is_new = false;
    };

    struct path_key
    {
        uint8_t *nodePathP;
        size_t length;
    };

    class Tree256
    {
    private:
        treeNode *rootNodeP;
        uint64_t visited_timesCount = 0; // just count for data I/O
        uint64_t linkJump_timesCount = 0;
        uint64_t cacheHit_timesCount = 0;
        size_t size0f_HVcache;
        size_t treeID;
        treeNode **HVcache_nodeP; // length -> size +1
        bool *HVcache_aliveState;
        uint32_t *HVcache_generation; // one generation per slot; changes on every assign/clear
        _stack<size_t> HVcache_freeSlots_stack; // save index of free slots

        bool auto_cache_eviction;
        bool speedUp_with_HVcacheStack;
        bool enabled_output_debugInfo;

        treeNode **tempNodeP_4easyFind = nullptr;

        std::mutex privateMutex;
        std::condition_variable backThread_CV;

        std::thread back_thread;
        bool backThread_stopRepuested = false;
        bool backThread_evictionRequested = false;
        bool backThread_failed = false;
        bool cache_underPressure = false;
        size_t cache_usedSlots = 0;
        uint64_t cache_admissionFailures = 0;

        void _print_general_debugInfo()
        {
            std::cout << "[Tree 256 0x" << std::hex << treeID << std::dec << "] current status... " << std::endl;
            std::cout << "<Visited times> " << visited_timesCount << std::endl;
            std::cout << "<Link jump times> " << linkJump_timesCount << std::endl;
            std::cout << "<Cache hit times> " << cacheHit_timesCount << std::endl;
            std::cout << "<Cache hit rate> " << ((linkJump_timesCount == 0) ? 0 : (double)cacheHit_timesCount/linkJump_timesCount) << std::endl;
            if (speedUp_with_HVcacheStack) {std::cout << "<HVcache freeSlotsStack size> " << HVcache_freeSlots_stack.get_stack_size() << std::endl; }
            std::cout << "<HVcache used slots> " << cache_usedSlots << std::endl;
        }

        /*
            input-- a pointer pointed to a node
            output-- a struct data
            do what-- visit the HVcache and check the node if it can be put into the cache
            tips-- if it's already in the cache, return it current index;
                -- if it's not, put it in and return its index if there's a free slot, or return cant;
                -- caller must hold the private lock;
        */
        resData_32u _can_putInto_cache(treeNode** nodeP=nullptr)
        {
            resData_32u res;
            resData_stack<size_t> res_stack;
            if (nodeP == nullptr || *nodeP == nullptr) {return res; } // cant in default
            treeNode *node = *nodeP;

            if (speedUp_with_HVcacheStack)
            {
                if (node->self_in_cache)
                {
                    size_t index = node->self_cacheIndex;
                    if (index >= 1 && index <= size0f_HVcache &&
                        node == HVcache_nodeP[index] && HVcache_aliveState[index]) // check if it's already in the cache
                    {
                        res.value32u = node->self_cacheIndex;
                        res.is_valid = true;
                        res.is_new = false;
                        goto can_put;
                    }
                    if (index >= 1 && index <= size0f_HVcache && node == HVcache_nodeP[index])
                    {
                        HVcache_nodeP[index] = nullptr;
                        HVcache_aliveState[index] = false;
                    }
                    node->self_in_cache = false;
                    node->self_cacheIndex = 0;
                }
                res_stack = HVcache_freeSlots_stack.pop();
                if (res_stack.isValid && !res.is_valid)
                {
                    size_t index = res_stack.data;
                    if (index >= 1 && index <= size0f_HVcache &&
                        !HVcache_aliveState[index] && HVcache_nodeP[index] == nullptr) // check if there's a free slot
                    {
                        res.value32u = static_cast<uint32_t>(index);
                        res.is_valid = true;
                    }
                }
            }
            if (!res.is_valid)
            {
                for (size_t index =1; index <= size0f_HVcache; ++index)
                {
                    if (HVcache_aliveState[index] && node == HVcache_nodeP[index]) // check if it's already in the cache
                    {
                        res.value32u = static_cast<uint32_t>(index);
                        res.is_valid = true;
                        res.is_new = false;
                        break;
                    }
                    else if (HVcache_aliveState[index] == false && res.is_valid == false) // check if there's a free slot
                    {
                        res.value32u = static_cast<uint32_t>(index);
                        res.is_valid = true;
                    }
                }
                if (!res.is_valid) // no free slot
                {
                    if (auto_cache_eviction)
                    {
                        ++cache_admissionFailures;
                        backThread_evictionRequested = true;
                        backThread_CV.notify_one();
                    }
                }
            }
            can_put:
            if (res.is_valid) // can put it in
            {
                const uint32_t index = res.value32u;
                if (!HVcache_aliveState[index] || HVcache_nodeP[index] != *nodeP)
                {
                    HVcache_nodeP[index] = node;
                    HVcache_aliveState[index] = true;
                    HVcache_generation[index] = _nextCacheGeneration(HVcache_generation[index]);
                    res.is_new = true;
                    ++cache_usedSlots;
                }
                node->self_in_cache = true;
                node->self_cacheIndex = index;
            }

            if (enabled_output_debugInfo)
            {
                std::cout << "[Tree 256] try to put a node into HVcache..." << std::endl;
                std::cout << "<Put into cache> " << (res.is_valid ? "success" : "failed") << std::endl;
                std::cout << "<Already in cache> " << (res.is_new ? "no" : "yes") << std::endl;
                _print_general_debugInfo();
            }
            return res;
        }

        /*
            input-- a pointer pointed to a node
            output-- true if success, false if not
            do what-- remove the node from the cache
            tips-- the infos of the node must be valid;
                -- caller must hold the private lock;
        */
        bool _remove_self_from_cache(treeNode* node)
        {
            if (node == nullptr) {return false; }
            if (!node->self_in_cache)
            {
                node->self_cacheIndex = 0;
                return false;
            }

            const uint32_t cacheIndex = node->self_cacheIndex;
            node->self_in_cache = false;
            node->self_cacheIndex = 0;
            if (cacheIndex == 0 || cacheIndex > size0f_HVcache) {return false; }
            if (HVcache_aliveState[cacheIndex] == false || HVcache_nodeP[cacheIndex] != node) {return false; }

            HVcache_aliveState[cacheIndex] = false;
            HVcache_nodeP[cacheIndex] = nullptr;
            HVcache_generation[cacheIndex] = _nextCacheGeneration(HVcache_generation[cacheIndex]);
            --cache_usedSlots;

            if (speedUp_with_HVcacheStack) {HVcache_freeSlots_stack.push(cacheIndex); }
            if (enabled_output_debugInfo)
            {
                std::cout << "[Tree 256] remove a node from HVcache..." << std::endl;
                _print_general_debugInfo();
            }
            return true;
        }

        /*
            input-- a pointer to a node
            output-- true if the node had a cache record
            do what-- clear a node's record about its link target; does not evict the target
            tips-- the target may be shared by several source nodes, so it stays in the cache;
                -- caller must hold the private lock;
        */
        bool _forget_link_cache(treeNode* node)
        {
            if (node == nullptr) {return false; }
            const bool hadRecord = node->is_linkNode_targetCached || node->linkNode_cacheIndex != 0;
            node->is_linkNode_targetCached = false;
            node->linkNode_cacheIndex = 0;
            node->linkNode_cacheGeneration = 0;
            if (enabled_output_debugInfo)
            {
                std::cout << "[Tree 256] clear the linknode's cache state..." << std::endl;
                _print_general_debugInfo();
            }
            return hadRecord;
        }

        /*
            input-- path of node, length of nodePath
            output-- true if exist, false if not
            do what-- check if a node exists by the path
            tips-- if the node exist, will set the global tempNodeP, for easy find;
                -- caller must hold the private lock;
        */
        bool _node_isExist(uint8_t* nodePathP, size_t length)
        {
            treeNode **nodeTP = &rootNodeP;
            if (nodePathP == nullptr) {return false; }
            if (rootNodeP == nullptr) {return false; }
            for (size_t index =0; index < length; ++index)
            {
                if ((*nodeTP)->childFP == nullptr) {return false; }
                uint8_t nodeIndex = nodePathP[index];
                if ((*nodeTP)->childFP[nodeIndex] == nullptr) {return false; }
                nodeTP = &((*nodeTP)->childFP[nodeIndex]);
            }
            tempNodeP_4easyFind = nodeTP;
            return true;
        }

        /*
            input-- path of node, length of nodePath
            output-- a pointer points to the node
            do what-- return the pointer points to the node if it exists, or nullptr
            tips-- nullptr path with length != 0 is invalid;
                -- caller must hold the private lock;
        */
        treeNode** _find_node(uint8_t* nodePathP, size_t length)
        {
            if (length == 0) {return &rootNodeP; }
            tempNodeP_4easyFind = nullptr;
            if (!_node_isExist(nodePathP, length)) {return nullptr; }
            treeNode **nodeTP = &rootNodeP;
            if (tempNodeP_4easyFind != nullptr)
            {
                nodeTP = tempNodeP_4easyFind;
                tempNodeP_4easyFind = nullptr;
            }
            else
            {
                for (size_t index =0; index < length; ++index)
                {
                    if ((*nodeTP)->childFP == nullptr) {return nullptr; }
                    uint8_t nodeIndex = nodePathP[index];
                    if ((*nodeTP)->childFP[nodeIndex] == nullptr) {return nullptr; }
                    nodeTP = &((*nodeTP)->childFP[nodeIndex]);
                }
            }
            return nodeTP;
        }

        /*
            input-- bools tha determines whether to perform the sweep operation and the downrade operation, uint8 tha as a penalty for be evicted
            output-- true if there're some nodes was evicted, or false
            do what-- traverse the cache and decide whether to evict some nodes
            tips-- the hit counts of nodes more than the minCount will not be evicted;
                -- if the hit_downGrade mode on, the hit counts of nodes will sub 20% before comparing with the minCount;
                -- if the slots of cache is full and no nodes was evicted in first traversal, will evict the node with the least hit counts;
                -- if a node was evicted, the hit counts of it will sub the penalty value;
                -- if the alive state of a slot is false, the pointer of this slot will be set to nullptr;
                -- if the pointer of a slot is nullptr, the alive state of this slot will be set to false;
                -- caller must hold the private lock;
        */
        bool _cache_eviction(bool sweep=false, bool hit_downGrade=false, uint8_t penalty=8u)
        {
            bool result = false, isFull = true;
            treeNode *leastNode = nullptr;
            uint32_t leastCount = UINT32_MAX;
            size_t evictedNodes_counts = 0;
            for (size_t index =1; index <= size0f_HVcache; ++index)
            {
                // broken slots -> fix and use as free slots
                if (!HVcache_aliveState[index])
                {
                    if (HVcache_nodeP[index] != nullptr)
                    {
                        HVcache_nodeP[index] = nullptr;
                        HVcache_generation[index] = _nextCacheGeneration(HVcache_generation[index]);
                        if (speedUp_with_HVcacheStack && !HVcache_freeSlots_stack.search_if_inStack(index)) {HVcache_freeSlots_stack.push(index); }
                    }
                    isFull = false;
                    continue;
                }
                if (HVcache_nodeP[index] == nullptr)
                {
                    if (HVcache_aliveState[index])
                    {
                        HVcache_aliveState[index] = false;
                        HVcache_generation[index] = _nextCacheGeneration(HVcache_generation[index]);
                        if (speedUp_with_HVcacheStack && !HVcache_freeSlots_stack.search_if_inStack(index)) {HVcache_freeSlots_stack.push(index); }
                    }
                    isFull = false;
                    continue;
                }

                // the node is valid
                treeNode *node = HVcache_nodeP[index];
                if (hit_downGrade) {node->hitCounts_4beJumped *= 0.8; }
                if (sweep && node->hitCounts_4beJumped <= minCounts_move2cache)
                {
                    bool resBT = _remove_self_from_cache(node);
                    if (!resBT) {continue; }
                    node->hitCounts_4beJumped = (node->hitCounts_4beJumped <= penalty) ? 0 : node->hitCounts_4beJumped - penalty;
                    result = true;
                    ++evictedNodes_counts;
                    continue;
                }

                // the node had not be evicted
                if (leastNode == nullptr)
                {
                    leastCount = node->hitCounts_4beJumped;
                    leastNode = node;
                }
                else if (node->hitCounts_4beJumped < leastCount)
                {
                    leastCount = node->hitCounts_4beJumped;
                    leastNode = node;
                }
            }
            if (enabled_output_debugInfo)
            {
                if (isFull && !result && leastNode != nullptr) {evictedNodes_counts = 1; }
                std::cout << "[Tree 256] cache eviction..." << std::endl;
                std::cout << "<Penalty Value of current eviction> " << penalty << std::endl;
                std::cout << "<Sweep mode> " << (sweep ? "enabled" : "disabled") << std::endl;
                std::cout << "<Hit DownGrade mode> " << (hit_downGrade ? "enabled" : "disabled") << std::endl;
                std::cout << "<HVcache is full, evict the least node> " << (isFull ? "yes" : "no") << std::endl;
                std::cout << "<Counts of Evicted nodes> " << evictedNodes_counts << std::endl;
                _print_general_debugInfo();
            }

            if (isFull && !result && leastNode != nullptr)
            {
                bool resBT = _remove_self_from_cache(leastNode);
                if (!resBT) {return false; }
                leastNode->hitCounts_4beJumped = (leastNode->hitCounts_4beJumped <= penalty) ? 0 : leastNode->hitCounts_4beJumped - penalty;
                result = true;
            }
            return result;
        }

        /*
            input-- a pointer pointed to a node
            output-- true if success, false if not
            do what-- create a children-node-pointer array with nullptr-filled and mount it to the node
            tips-- if the node already points to a children-node-pointer array, it will do nothing and return true;
                -- caller must hold the private lock;
        */
        bool _create_childrenArray(treeNode** nodeP)
        {
            if (nodeP == nullptr || *nodeP == nullptr) {return false; }
            if ((*nodeP)->childFP != nullptr) {return true; }
            (*nodeP)->childFP = new treeNode *[children_size]();
            return true;
        }

        /*
            input-- path of node, length of nodePath
            output-- a pointer points to the target node if success, or nullptr if args invalid
            do what-- create the children array and missing child node, ensure every node along the path exists
            tips-- length == 0 returns &rootNodeP;
                -- nullptr path with length != 0 is invalid;
                -- this func only ensures structure, it does not write dataP;
                -- caller must hold the private lock;
        */
        treeNode** _mount_node(uint8_t* nodePathP, size_t length)
        {
            if (nodePathP == nullptr && length != 0) {return nullptr; }
            treeNode **nodeLP = &rootNodeP;
            if (*nodeLP == nullptr) {return nullptr; }

            for (size_t index =0; index < length; ++index)
            {
                if (!_create_childrenArray(nodeLP)) {return nullptr; }

                treeNode **nodeTP = &((*nodeLP)->childFP[nodePathP[index]]);
                if (*nodeTP == nullptr) {*nodeTP = new treeNode(); }

                nodeLP = nodeTP;
            }

            if (enabled_output_debugInfo)
            {
                std::cout << "[Tree 256] mount node..." << std::endl;
                std::cout << "<Path> --=[";
                for (size_t index =0; index < length; ++index)
                {
                    printf("%02x ", nodePathP[index]);
                }
                std::cout << "]" << std::endl;
                _print_general_debugInfo();
            }
            return nodeLP;
        }

        /*
            input-- a pointer pointed to a node
            output-- true if success, false if not
            do what-- recursively release the entire node tree rooted at this node
            tips-- if a node has no children-node-pointer array, will return true;
                -- release the node, its external path and its own cache slot;
                -- does not release datas, and does not release the nodes it links to;
                -- caller must hold the private lock;
        */
        bool _free_nodeTree(treeNode** nodePP)
        {
            if (nodePP == nullptr || *nodePP == nullptr) {return false; }
            treeNode *nodeP = *nodePP;
            *nodePP = nullptr;

            _remove_self_from_cache(nodeP);

            if (treeNode **children = nodeP->childFP)
            {
                for (size_t index = 0; index < children_size; ++index)
                {
                    _free_nodeTree(&children[index]);
                }
                delete[] children;
                nodeP->childFP = nullptr;
            }
            delete[] nodeP->externalRelatedLink_nodePathP;
            nodeP->externalRelatedLink_nodePathP = nullptr;
            delete nodeP;

            return true;
        }

        /*
            input-- the pointer pointed to a node; optional targetNodeP resolved from its external link
            output-- true if a new target was inserted into the cache, false otherwise
            do what-- try to put the node linked by the specified node into the cache
            tips-- nodeP -> externalRelatedLink_node as targetNode;
                -- targetNodeP, when provided, must be the node resolved from nodeP's external link;
                -- the target is cached only when targetNode->hitCounts_4beJumped is above the threshold;
                -- if the targetNode is already in the cache, return false;
                -- caller must hold the private lock;
        */
        bool _put2cache(treeNode** nodeP, treeNode** targetNodeP = nullptr)
        {
            if (nodeP == nullptr || *nodeP == nullptr) {return false; }
            if ((*nodeP)->externalRelatedLink_nodePathP == nullptr
                 || (*nodeP)->length_externaRelatedlLink_nodePath == 0) {return false; }

            if (targetNodeP == nullptr)
            {
                targetNodeP = _find_node((*nodeP)->externalRelatedLink_nodePathP, (*nodeP)->length_externaRelatedlLink_nodePath);
            }
            if (targetNodeP == nullptr || *targetNodeP == nullptr) {return false; }
            if ((*targetNodeP)->hitCounts_4beJumped <= minCounts_move2cache) {return false; }

            // Only trust linkNode_cacheIndex while its slot still points at this target.
            const uint32_t oldIndex = (*nodeP)->linkNode_cacheIndex;
            if (oldIndex != 0 && oldIndex <= size0f_HVcache && HVcache_aliveState[oldIndex]
                && HVcache_nodeP[oldIndex] == *targetNodeP)
            {
                (*nodeP)->is_linkNode_targetCached = true;
                (*nodeP)->linkNode_cacheIndex = oldIndex;
                (*nodeP)->linkNode_cacheGeneration = HVcache_generation[oldIndex];
                return false; // target is already cached
            }
            (*nodeP)->linkNode_cacheIndex = 0;
            (*nodeP)->linkNode_cacheGeneration = 0;
            (*nodeP)->is_linkNode_targetCached = false;

            resData_32u res = _can_putInto_cache(targetNodeP);
            if (res.is_valid) // can put it in
            {
                (*nodeP)->is_linkNode_targetCached = true;
                (*nodeP)->linkNode_cacheIndex = res.value32u;
                (*nodeP)->linkNode_cacheGeneration = HVcache_generation[res.value32u];
                return res.is_new;
            }
            return false;
        }

        /*
            input-- path of node, length of nodePath
            output-- true if a new target was inserted into the cache, false otherwise
            do what-- resolve the node by path, then try to put its linked node into the cache
            tips-- nodePath -> nodeP -> externalRelatedLink_node as targetNode;
                -- the target is cached only when targetNode->hitCounts_4beJumped is above the threshold;
                -- if the targetNode is already in the cache, return false;
                -- caller must hold the private lock;
        */
        bool _put2cache(uint8_t* nodePathP, size_t length)
        {
            treeNode **nodeP = _find_node(nodePathP, length);
            return _put2cache(nodeP);
        }

        /*
            input-- the index of the cache slot
            output-- a pointer points to the node
            do what-- return the pointer of the node if it exists in cache, or nullptr
        */
        treeNode** _find_from_cache(size_t cacheIndex)
        {
            if (cacheIndex == 0 || cacheIndex > size0f_HVcache) {return nullptr; }
            if (HVcache_aliveState[cacheIndex] == false || HVcache_nodeP[cacheIndex] == nullptr) {return nullptr; }

            return HVcache_nodeP + cacheIndex;
        }

        /*
            input-- a pointer pointed to a node
            output-- the index of the cache slot
            do what-- return the index of the cache slot if it exists, or return 0
        */
        size_t _find_from_cache(treeNode** nodeP)
        {
            if (nodeP == nullptr || *nodeP == nullptr) {return 0; }
            treeNode *node = *nodeP;
            if (node->self_in_cache && node->self_cacheIndex > 0)
            {return _find_from_cache(node->self_cacheIndex) != nullptr ? node->self_cacheIndex : 0; }
            for (size_t index =1; index <= size0f_HVcache; ++index)
            {
                if (HVcache_aliveState[index] && HVcache_nodeP[index] == *nodeP) {return index; }
            }
            return 0;
        }

        /*
            input-- the pointer pointed to the dst node, path of node to linked, length of nodePath
            output-- true if success, false if args invalid or link failed
            do what-- link a node to another node
            tips-- the dst and src nodes must exist;
                -- a later link_node on the same node overwrites the old pointer with freeing it;
                -- caller must hold the private lock;
        */
        bool _link_node(treeNode** dstNodeP, uint8_t* linkPathP, size_t length_linkedPath)
        {
            if (dstNodeP == nullptr) {return false; }
            if (linkPathP == nullptr && length_linkedPath != 0) {return false; }
            //std::unique_lock<std::mutex> lock(privateMutex);

            treeNode *dstNode = *dstNodeP;
            if (dstNode == nullptr) {return false; }

            uint8_t *linkPath_copy = nullptr;
            if (length_linkedPath != 0)
            {
                linkPath_copy = new uint8_t[length_linkedPath]; // may std::bad_alloc
                std::memcpy(linkPath_copy, linkPathP, length_linkedPath);
            }

            treeNode **linkNodeP = _find_node(linkPath_copy, length_linkedPath);
            if (linkNodeP == nullptr || *linkNodeP == nullptr)
            {
                delete[] linkPath_copy;
                return false;
            }

            delete[] dstNode->externalRelatedLink_nodePathP;
            dstNode->externalRelatedLink_nodePathP = linkPath_copy;
            dstNode->length_externaRelatedlLink_nodePath = length_linkedPath;
            dstNode->has_externalLink = true;

            _forget_link_cache(dstNode);
            return true;
        }

        /*
            input-- the pointer pointed to a node
            output-- a pointer pointes to a node if it exists, or nullptr
            do what-- return the pointer of the node linked by the node from input if it exists and args valid
            tips-- find from cache at first when the node from input says the link node is in cache;
                -- a cache hit requires a live slot with the same generation recorded by the source node;
                -- if the slot was cleared, evicted or reused, clear the source record and find it by path;
                -- caller must hold the private lock;
        */
        treeNode* _get_linkNode(treeNode** nodeP)
        {
            if (nodeP == nullptr) {return nullptr; }
            //std::unique_lock<std::mutex> lock(privateMutex);

            treeNode *node = *nodeP;
            if (node == nullptr) {return nullptr; }
            if (!node->has_externalLink) {return nullptr; }
            if (node->externalRelatedLink_nodePathP == nullptr && node->length_externaRelatedlLink_nodePath != 0) {return nullptr; }
            if (node->length_externaRelatedlLink_nodePath == 0)
            {
                if (rootNodeP->hitCounts_4beJumped != UINT32_MAX) {++rootNodeP->hitCounts_4beJumped; }
                if (linkJump_timesCount != UINT64_MAX) {++linkJump_timesCount; }
                return rootNodeP;
            }

            treeNode **resNodeP = nullptr;
            if (node->is_linkNode_targetCached)
            {
                const uint32_t cacheIndex = node->linkNode_cacheIndex;
                bool cacheHit = false;
                if (cacheIndex != 0 && cacheIndex <= size0f_HVcache
                    && HVcache_aliveState[cacheIndex]
                    && HVcache_nodeP[cacheIndex] != nullptr
                    && HVcache_generation[cacheIndex] == node->linkNode_cacheGeneration)
                {
                    treeNode *cachedNode = HVcache_nodeP[cacheIndex];
                    if (cachedNode->self_in_cache && cachedNode->self_cacheIndex == cacheIndex)
                    {
                        resNodeP = HVcache_nodeP + cacheIndex;
                        cacheHit = true;
                    }
                }
                if (cacheHit)
                {
                    treeNode *cacheNode = *resNodeP;
                    if (cacheNode->hitCounts_4beJumped != UINT32_MAX) {++cacheNode->hitCounts_4beJumped; }
                    if (cacheHit_timesCount != UINT64_MAX) {++cacheHit_timesCount; }
                    if (linkJump_timesCount != UINT64_MAX) {++linkJump_timesCount; }
                    if (enabled_output_debugInfo)
                    {
                        std::cout << "[Tree 256] get the link node from HVcache..." << std::endl;
                        _print_general_debugInfo();
                    }
                    return cacheNode;
                }
                // Slot was cleared, evicted or reused; the path is the source of truth.
                _forget_link_cache(node);
            }

            resNodeP = _find_node(node->externalRelatedLink_nodePathP, node->length_externaRelatedlLink_nodePath);
            if (resNodeP == nullptr || *resNodeP == nullptr) {return nullptr; }

            treeNode *targetNode = *resNodeP;
            if (targetNode->hitCounts_4beJumped != UINT32_MAX) {++targetNode->hitCounts_4beJumped; }
            if (targetNode->hitCounts_4beJumped > minCounts_move2cache) {_put2cache(nodeP, resNodeP); }
            if (linkJump_timesCount != UINT64_MAX) {++linkJump_timesCount; }

            if (enabled_output_debugInfo)
            {
                std::cout << "[Tree 256] get the link node..." << std::endl;
                _print_general_debugInfo();
            }
            return targetNode;
        }

        /*
            input-- the running time of the thread, bool tha need or not to evict cache
            output-- integer value
            do what-- run a cycle of the thread, do cache eviction in need
            tips-- caller must hold the private lock;
        */
        int _thread_run_aCycle(size_t running_times=0, bool need_eviction=false)
        {
            // auto cache eviction
            if (need_eviction) {_cache_eviction(true, true); return 0; }
            bool sweep = false, hit_downGrade = false;
            uint8_t penalty_value = 4u;
            if (running_times % 5 == 0) {sweep = true; }
            else if (running_times % 7 == 0) {sweep = true; penalty_value = 8u; }
            else if (running_times % 3 == 0) {hit_downGrade = true; }
            else {return 0; }

            _cache_eviction(sweep, hit_downGrade, penalty_value);

            return 0;
        }

        /*
            input-- none
            output-- none
            do what-- manage the cache eviction
            tips-- hold private lock;
        */
        void _thread_loop() noexcept
        {
            try
            {
                std::unique_lock<std::mutex> lock(privateMutex);
                uint16_t wait_time_unitSec = 16;
                size_t cache_usedSlots_checkPoint = cache_usedSlots;
                //size_t last_cache_usedSlots_delta = 0;
                size_t running_times = 0;
                using Clock = std::chrono::steady_clock;
                time_point last_time = Clock::now();

                for (;;)
                {
                    backThread_CV.wait_for(lock, std::chrono::seconds(wait_time_unitSec), [this]()
                    {
                        return backThread_evictionRequested || backThread_stopRepuested;
                    });

                    size_t usedSlots_delta = cache_usedSlots > cache_usedSlots_checkPoint ?
                            cache_usedSlots - cache_usedSlots_checkPoint : 0;
                    time_point now = Clock::now();
                    float64_t waitet_time_unitSec = std::chrono::duration_cast<std::chrono::duration<float64_t>>(now - last_time).count();
                    last_time = now;
                    float64_t usedSlots_speed = waitet_time_unitSec > 0.0 ? usedSlots_delta / waitet_time_unitSec : 0;
                    float64_t cache_used_rate = (float64_t)cache_usedSlots / size0f_HVcache;
                    bool need_eviction = backThread_evictionRequested || cache_used_rate > 0.86;

                    if (cache_used_rate > 0.75 || usedSlots_speed > 8) {wait_time_unitSec = 8; }
                    else if (cache_used_rate > 0.5 || usedSlots_speed > 3) {wait_time_unitSec = 16; }
                    else if (cache_used_rate > 0.3 || usedSlots_speed > 1.5) {wait_time_unitSec = 32; }
                    else {wait_time_unitSec = 128; }

                    if (backThread_stopRepuested) {break; }
                    backThread_evictionRequested = false;

                    _thread_run_aCycle(running_times, need_eviction);
                    ++running_times;
                    cache_usedSlots_checkPoint = cache_usedSlots;
                    //last_cache_usedSlots_delta = usedSlots_delta;
                }
            }
            catch (...)
            {
                if (enabled_output_debugInfo) {printf("[Tree 256 0x%zx] back thread exited with exception...\n", treeID); }
                std::unique_lock<std::mutex> lock(privateMutex);
                backThread_failed = true;
            }
        }

    public:
        //std::mutex publicMutex;

        Tree256(size_t HVcache_size=HVcache_minSize, bool Auto_Cache_Eviction=false, bool use_HVcacheStack_2speedUP=false, bool print_debugInfo=false)
         : rootNodeP(nullptr),
         size0f_HVcache(std::max(HVcache_minSize, HVcache_size)),
         HVcache_nodeP(nullptr),
         HVcache_aliveState(nullptr),
         HVcache_generation(nullptr),
         auto_cache_eviction(Auto_Cache_Eviction),
         speedUp_with_HVcacheStack(use_HVcacheStack_2speedUP),
         enabled_output_debugInfo(print_debugInfo)
        {
            // Build everything under unique_ptr first: if one allocation throws,
            // the already-allocated blocks are released even though ~Tree256 is not called.
            std::unique_ptr<treeNode> root(new treeNode());
            std::unique_ptr<treeNode *[]> nodeCache(new treeNode *[size0f_HVcache +1]());
            std::unique_ptr<bool[]> aliveState(new bool[size0f_HVcache +1]());
            std::unique_ptr<uint32_t[]> generation(new uint32_t[size0f_HVcache +1]());

            treeID = _tree_IDG.fetch_add(1, std::memory_order_relaxed);
            rootNodeP = root.get();
            HVcache_nodeP = nodeCache.get();
            HVcache_aliveState = aliveState.get();
            HVcache_generation = generation.get();

            // init the stack save the indexes of free cache slots
            if (speedUp_with_HVcacheStack) for (size_t index = size0f_HVcache; index >= 1; --index)
            {
                if (aliveState[index] == false && nodeCache[index] == nullptr) {HVcache_freeSlots_stack.push(index); }
            }

            if (auto_cache_eviction)
            {
                try {back_thread = std::thread(&Tree256::_thread_loop, this); }
                catch (...)
                {
                    rootNodeP = nullptr;
                    HVcache_nodeP = nullptr;
                    HVcache_aliveState = nullptr;
                    HVcache_generation = nullptr;
                    throw;
                }
            }

            root.release();
            nodeCache.release();
            aliveState.release();
            generation.release();

            if (enabled_output_debugInfo)
            {
                printf("[Tree 256] tree 0x%016zx init completed...\n", treeID);
                printf("<HVcache size> %zu\n", size0f_HVcache);
                printf("<Auto cache eviction> %s\n", auto_cache_eviction ? "enabled" : "disabled");
                printf("<Speed up with HVcache stack> %s\n", speedUp_with_HVcacheStack ? "enabled" : "disabled");
                printf("<Print debug info> %s\n", enabled_output_debugInfo ? "enabled" : "disabled");
                printf("\n");
            }

        }

        Tree256(const Tree256 &) = delete;
        Tree256 &operator=(const Tree256 &) = delete;


        /*
            input-- path of node(must be exist), length of nodePath
            output-- true if success, false if not
            do what-- create a children-node-pointer array with nullptr-filled and mount it to the node
            tips-- if the node already points to a children-node-pointer array, it will do nothing and return true;
                -- the public API of the private func _create_childrenArray();
                -- hold private lock;
        */
        bool createChildren(uint8_t* nodePathP, size_t length)
        {
            std::unique_lock<std::mutex> lock(privateMutex);
            treeNode **nodeP = _find_node(nodePathP, length);
            return _create_childrenArray(nodeP);
        }

        /*
            input-- path of node, length of nodePath, the global pointer of data
            output-- true if success, false if args invalid or mount failed
            do what-- ensure the path exists, then write dataGP into the target node
            tips-- dataGP is a non-owning pointer; the tree does not delete old/new data;
                -- the data must be maintained by the owner;
                -- a later put_data on the same path overwrites the old pointer without freeing it;
                -- hold private lock;
        */
        bool put_data(uint8_t* nodePathP, size_t length, Type* dataGP)
        {
            if (dataGP == nullptr)  {return false; }
            std::unique_lock<std::mutex> lock(privateMutex);

            treeNode **targetNodeP = _mount_node(nodePathP, length);
            if (targetNodeP == nullptr) {return false; }

            (*targetNodeP)->dataP = dataGP;
            ++visited_timesCount;
            return true;
        }

        /*
            input-- path of node, length of nodePath
            output-- return the pointer of the data if it exists, or nullptr
            do what-- get the data of the node if it exists
            tips-- if the length == 0, return the data of the root node;
                -- hold private lock;
        */
        Type* get_data(uint8_t* nodePathP, size_t length)
        {
            if (nodePathP == nullptr && length != 0) {return nullptr; }
            std::unique_lock<std::mutex> lock(privateMutex);

            treeNode **targetNodeP = _find_node(nodePathP, length);
            if (targetNodeP == nullptr) {return nullptr; }
            ++visited_timesCount;
            return (*targetNodeP)->dataP;
        }

        /*
            input-- path of node, length of nodePath
            output-- true if success, false if args invalid or erase failed
            do what-- erase the data of the node if it exists
            tips-- if the length == 0, erase the data of the root node;
                -- hold private lock;
        */
        bool erase_data(uint8_t* nodePathP, size_t length)
        {
            if (nodePathP == nullptr && length != 0) {return false; }
            std::unique_lock<std::mutex> lock(privateMutex);

            treeNode **targetNodeP = _find_node(nodePathP, length);
            if (targetNodeP == nullptr) {return false; }

            (*targetNodeP)->dataP = nullptr;
            ++visited_timesCount;
            return true;
        }

        /*
            input-- path of node, length of nodePath, path of node to linked, length of link_nodePath
            output-- true if success, false if args invalid or link failed
            do what-- link a node to another node
            tips-- the dst and src nodes must exist;
                -- a later link_node on the same node overwrites the old pointer with freeing it;
                -- hold private lock;
        */
        bool link_node(uint8_t* dst_nodePathP, size_t from_dstNodePath, uint8_t* linkPathP, size_t length_linkedPath)
        {
            std::unique_lock<std::mutex> lock(privateMutex);
            treeNode** dstNodeP = _find_node(dst_nodePathP, from_dstNodePath);
            if (dstNodeP == nullptr) {return false; }
            return _link_node(dstNodeP, linkPathP, length_linkedPath);
        }

        /*
            input-- path of node, length of nodePath
            output-- a pointer pointes to a node if it exists, or nullptr
            do what-- return the pointer of the node linked by the node from input if it exists and args valid
            tips-- find from cache at first when the node from input says the link node is in cache;
                -- a cache hit requires a live slot with the same generation recorded by the source node;
                -- if the slot was cleared, evicted or reused, clear the source record and find it by path;
                -- hold private lock;
        */
        treeNode* get_linkNode(uint8_t* nodePathP, size_t length)
        {
            std::unique_lock<std::mutex> lock(privateMutex);
            treeNode **targetNodeP = _find_node(nodePathP, length);
            return _get_linkNode(targetNodeP);
        }

        /*
            input-- path of node, length of nodePath, times to jump
            output-- the pointer of the data
            do what-- jump times by the links, and get the data from the last node if it exists
            tips-- if the jump times from input is 0, return the data of the node from input if it exists;
                -- hold private lock;
        */
        Type* get_linkData(uint8_t* nodePathP, size_t length, size_t jump_times=1)
        {
            std::unique_lock<std::mutex> lock(privateMutex);
            treeNode **firstNodeP = _find_node(nodePathP, length);
            if (firstNodeP == nullptr) {return nullptr; }
            treeNode *targetNodeP = *firstNodeP;
            if (targetNodeP == nullptr) {return nullptr; }
            if (jump_times == 0) {return targetNodeP->dataP; }
            for (size_t index =0; index < jump_times; ++index)
            {
                targetNodeP = _get_linkNode(&targetNodeP);
                if (targetNodeP == nullptr) {return nullptr; }
            }
            ++visited_timesCount;
            return targetNodeP->dataP;
        }

        /*
            input-- path of node, length of nodePath
            output-- true if success, false if args invalid or free failed
            do what-- free the node tree
            tips-- if a node has no children-node-pointer array, will return true;
                -- release the node, its external path and its own cache slot; does not release datas;
                -- cant release from the root node;
                -- hold private lock;
        */
        bool free_nodeTree(uint8_t* nodePathP, size_t length)
        {
            std::unique_lock<std::mutex> lock(privateMutex);
            treeNode **targetNodeP = _find_node(nodePathP, length);
            if (targetNodeP == nullptr || targetNodeP == &rootNodeP) {return false; }
            return _free_nodeTree(targetNodeP);
        }

        /*
            input-- bools tha determines whether to perform the sweep operation and the downrade operation, uint8 tha as a penalty for be evicted
            output-- true if there're some nodes was evicted, or false
            do what-- traverse the cache and decide whether to evict some nodes
            tips-- the hit counts of nodes more than the minCount will not be evicted;
                -- if the auto cache eviction is on, cant cache eviction manually;
                -- if the hit_downGrade mode on, the hit counts of nodes will sub 20% before comparing with the minCount;
                -- if the slots of cache is full and no nodes was evicted in first traversal, will evict the node with the least hit counts;
                -- if a node was evicted, the hit counts of it will sub the penalty value;
                -- if the alive state of a slot is false, the pointer of this slot will be set to nullptr;
                -- if the pointer of a slot is nullptr, the alive state of this slot will be set to false;
                -- hold private lock;
        */
        bool cache_eviction(bool sweep=false, bool hit_downGrade=false, uint8_t penalty_value=8u)
        {
            if (auto_cache_eviction) {return false; }
            std::unique_lock<std::mutex> lock(privateMutex);
            return _cache_eviction(sweep, hit_downGrade, penalty_value);
        }

        /*
            input-- none
            output-- the hit rate of cache
            do what-- return the hit rate of cache
            tips-- if the link jump times is 0, return 0.0;
                -- hold private lock;
        */
        float64_t get_cacheHit_rate()
        {
            std::unique_lock<std::mutex> lock(privateMutex);
            if (linkJump_timesCount == 0) {return 0.0; }
            return (float64_t)cacheHit_timesCount / linkJump_timesCount;
        }

        /*
            input-- none
            output-- the alive state of back thread
            do what-- return the alive state of the back thread
            tips-- hold private lock;
        */
        bool get_backThread_alive()
        {
            std::unique_lock<std::mutex> lock(privateMutex);
            return auto_cache_eviction ? !backThread_failed : false;
        }

        /*
            tips-- hold private lock;
                -- if the layer is too deep, it's recommended to manually release it in segments starting from the end;
        */
        ~Tree256()
        {
            {
                std::unique_lock<std::mutex> lock(privateMutex);
                backThread_stopRepuested = true;
            }
            backThread_CV.notify_all();
            if (back_thread.joinable()) {back_thread.join(); }

            std::unique_lock<std::mutex> lock(privateMutex);
            _free_nodeTree(&rootNodeP);
            //delete rootNodeP;
            delete[] HVcache_nodeP;
            delete[] HVcache_aliveState;
            delete[] HVcache_generation;
            if (enabled_output_debugInfo)
            {
                printf("[/Tree 256 0x%zx] Destroyed...\n", treeID);
            }
        }

    };


};






/* ===== extC facade (from lib_extC.cpp; public types are in the header) ===== */

# define EC extern "C"


EC using Type = CKtree::Type;
EC using node = CKtree::treeNode;

EC const size_t children_size = CKtree::children_size;
EC const size_t HVcache_minSize = CKtree::HVcache_minSize;
EC const uint32_t minCounts_move2cache = CKtree::minCounts_move2cache;

namespace
{
    struct TreeSlot
    {
        std::unique_ptr<CKtree::Tree256> tree;
        uint64_t generation =0;
    };

    struct nodeSlot
    {
        std::unique_ptr<node> nodes;
        uint64_t generation =0;
    };

    struct TreeRegistry
    {
        _stack<uint32_t> free_indices;
        std::mutex mutex;
        std::unique_ptr<TreeSlot[]> slots;
        size_t capacity =0;
        size_t live = 0;
        bool initialized = false;
    };

    TreeRegistry &registry()
    {
        static TreeRegistry regi;
        return regi;
    }

    bool isValidCapacity(size_t num)
    {return num > 0 && num <= static_cast<size_t>(UINT32_MAX - 1u); }

    TreeHandle_large packHandle(uint32_t index=0, uint64_t generation=0)
    {
        TreeHandle_large handle; handle.generation = generation; handle.slot_index = index;
        return handle;
    }

    [[maybe_unused]] nodeHandle packNodeHandle(uint32_t index=0, uint64_t generation=0)
    {
        nodeHandle handle; handle.generation = generation; handle.slot_index = index;
        return handle;
    }

    bool cmp_treeHandle(TreeHandle_large h1, TreeHandle_large h2)
    {return h1.generation == h2.generation && h1.slot_index == h2.slot_index; }

    bool isValidHandle(TreeHandle_large handle)
    {
        uint32_t index = handle.slot_index;
        return index > 0 && index <= registry().capacity && handle.generation != 0;
    }

    [[maybe_unused]] bool isValidPath(path_key key)
    {return key.nodePath != nullptr && key.length > 0; }

};

EC bool init(size_t max_tree_size)
{
    if (!isValidCapacity(max_tree_size)) {return false; }

    TreeRegistry &regi = registry();
    std::unique_lock<std::mutex> lock(regi.mutex);
    if (regi.initialized) {return true; }

    try
    {
        std::unique_ptr<TreeSlot[]> slots(new TreeSlot[max_tree_size +1u]);
        std::unique_ptr<_stack<uint32_t>> free_indices(new _stack<uint32_t>);
        for (size_t index=max_tree_size; index > 0; --index)
        {
            free_indices->push(static_cast<uint32_t>(index));
        }

        regi.slots = std::move(slots);
        regi.free_indices = *std::move(free_indices);
        regi.capacity = max_tree_size;
        regi.live = 0;
        regi.initialized = true;
        return true;
    }
    catch(...) {return false; }
}

EC TreeHandle_large new_tree(size_t HVcache_size, bool auto_cache_eviction, bool speedUp_with_fast_stack, bool print_debug_info)
{
    TreeHandle_large defaultRes = packHandle();
    if (!init()) {return defaultRes; }

    TreeRegistry &regi = registry();
    std::unique_lock<std::mutex> lock(regi.mutex);
    if (regi.free_indices.isEmpty()) {return defaultRes; }

    const uint32_t index = regi.free_indices.top().data; // already locked mutex and check if empty, so can
    if (index ==0 || index > regi.capacity) {return defaultRes; }
    const uint64_t next_generation = regi.slots[index].generation +1u;
    if (next_generation == 0) {return defaultRes; } // wow

    try
    {
        std::unique_ptr<CKtree::Tree256> tree(new CKtree::Tree256(
            HVcache_size, auto_cache_eviction, speedUp_with_fast_stack, print_debug_info
        ));
        regi.slots[index].tree = std::move(tree);
        regi.slots[index].generation = next_generation;
        regi.free_indices.pop();
        ++regi.live;
        return packHandle(index, next_generation);
    }
    catch(...) {return defaultRes; }
}

EC bool destroy_tree(TreeHandle_large tree)
{
    TreeHandle_large nullHandle = packHandle();
    if (cmp_treeHandle(tree, nullHandle)) {return false; }
    const uint32_t index = tree.slot_index;
    const uint64_t generation = tree.generation;

    TreeRegistry &regi = registry();
    std::unique_ptr<CKtree::Tree256> dying_tree;
    {
        std::unique_lock<std::mutex> lock(regi.mutex);
        if (!regi.initialized || index > regi.capacity) {return false; }

        TreeSlot &slot = regi.slots[index];
        if (!slot.tree || slot.generation != generation) {return false; }

        dying_tree = std::move(slot.tree);
        if (slot.generation != UINT64_MAX) {regi.free_indices.push(index); }
        --regi.live;
    }
    return true;
}

EC size_t live_tree_count()
{
    TreeRegistry &regi = registry();
    std::unique_lock<std::mutex> lock(regi.mutex);
    return regi.live;
}

EC size_t get_capacity()
{
    TreeRegistry &regi = registry();
    std::unique_lock<std::mutex> lock(regi.mutex);
    return regi.capacity;
}

EC result_bool createChildren(TreeHandle_large tree, path_key key)
{
    result_bool res;
    TreeRegistry &regi = registry(); try
    {
        std::unique_lock<std::mutex> lock(regi.mutex);
        if (!isValidHandle(tree)) {return res; }
        ++res.progress;
        const uint64_t generation = tree.generation;
        const uint32_t index = tree.slot_index;
        if (!regi.initialized || regi.slots[index].tree == nullptr ||
            generation != regi.slots[index].generation) {return res; }
        ++res.progress;

        res.value = regi.slots[index].tree->createChildren(key.nodePath, key.length);
        res.success = true;
    }
    catch(...) {}
    return res;
}

EC result_bool put_data(TreeHandle_large tree, path_key key, Type* dataGP)
{
    result_bool res;
    TreeRegistry &regi = registry(); try
    {
        std::unique_lock<std::mutex> lock(regi.mutex);
        if (!isValidHandle(tree)) {return res; }
        ++res.progress;
        const uint64_t generation = tree.generation;
        const uint32_t index = tree.slot_index;
        if (!regi.initialized || regi.slots[index].tree == nullptr ||
            generation != regi.slots[index].generation) {return res; }
        ++res.progress;

        res.value = regi.slots[index].tree->put_data(key.nodePath, key.length, dataGP);
        res.success = true;
    }
    catch(...) {}
    return res;
}

EC result_data get_data(TreeHandle_large tree, path_key key)
{
    result_data res;
    TreeRegistry &regi = registry(); try
    {
        std::unique_lock<std::mutex> lock(regi.mutex);
        if (!isValidHandle(tree)) {return res; }
        ++res.progress;
        const uint64_t generation = tree.generation;
        const uint32_t index = tree.slot_index;
        if (!regi.initialized || regi.slots[index].tree == nullptr ||
            generation != regi.slots[index].generation) {return res; }
        ++res.progress;

        res.value = regi.slots[index].tree->get_data(key.nodePath, key.length);
        res.success = true;
    }
    catch(...) {}
    return res;
}

EC result_bool erase_data(TreeHandle_large tree, path_key key)
{
    result_bool res;
    TreeRegistry &regi = registry(); try
    {
        std::unique_lock<std::mutex> lock(regi.mutex);
        if (!isValidHandle(tree)) {return res; }
        ++res.progress;
        const uint64_t generation = tree.generation;
        const uint32_t index = tree.slot_index;
        if (!regi.initialized || regi.slots[index].tree == nullptr ||
            generation != regi.slots[index].generation) {return res; }
        ++res.progress;

        res.value = regi.slots[index].tree->erase_data(key.nodePath, key.length);
        res.success = true;
    }
    catch(...) {}
    return res;
}

EC result_bool link_node(TreeHandle_large tree, path_key dst_key, path_key link_key)
{
    result_bool res;
    TreeRegistry &regi = registry(); try
    {
        std::unique_lock<std::mutex> lock(regi.mutex);
        if (!isValidHandle(tree)) {return res; }
        ++res.progress;
        const uint64_t generation = tree.generation;
        const uint32_t index = tree.slot_index;
        if (!regi.initialized || regi.slots[index].tree == nullptr ||
            generation != regi.slots[index].generation) {return res; }
        ++res.progress;

        res.value = regi.slots[index].tree->link_node(dst_key.nodePath, dst_key.length, link_key.nodePath, link_key.length);
        res.success = true;
    }
    catch(...) {}
    return res;
}

result_node get_linkNode(TreeHandle_large tree, path_key key)
{
    result_node res;
    TreeRegistry &regi = registry(); try
    {
        std::unique_lock<std::mutex> lock(regi.mutex);
        if (!isValidHandle(tree)) {return res; }
        ++res.progress;
        const uint64_t generation = tree.generation;
        const uint32_t index = tree.slot_index;
        if (!regi.initialized || regi.slots[index].tree == nullptr ||
            generation != regi.slots[index].generation) {return res; }
        ++res.progress;

        res.value = regi.slots[index].tree->get_linkNode(key.nodePath, key.length);
        res.success = true;
    }
    catch(...) {}
    return res;
}

EC result_data get_linkData(TreeHandle_large tree, path_key key, size_t jump_times)
{
    result_data res;
    TreeRegistry &regi = registry(); try
    {
        std::unique_lock<std::mutex> lock(regi.mutex);
        if (!isValidHandle(tree)) {return res; }
        ++res.progress;
        const uint64_t generation = tree.generation;
        const uint32_t index = tree.slot_index;
        if (!regi.initialized || regi.slots[index].tree == nullptr ||
            generation != regi.slots[index].generation) {return res; }
        ++res.progress;

        res.value = regi.slots[index].tree->get_linkData(key.nodePath, key.length, jump_times);
        res.success = true;
    }
    catch(...) {}
    return res;
}

EC result_bool free_nodeTree(TreeHandle_large tree, path_key key)
{
    result_bool res;
    TreeRegistry &regi = registry(); try
    {
        std::unique_lock<std::mutex> lock(regi.mutex);
        if (!isValidHandle(tree)) {return res; }
        ++res.progress;
        const uint64_t generation = tree.generation;
        const uint32_t index = tree.slot_index;
        if (!regi.initialized || regi.slots[index].tree == nullptr ||
            generation != regi.slots[index].generation) {return res; }
        ++res.progress;

        res.value = regi.slots[index].tree->free_nodeTree(key.nodePath, key.length);
        res.success = true;
    }
    catch(...) {}
    return res;
}

EC result_bool cache_eviction(TreeHandle_large tree, bool sweep, bool hit_downGrade, uint8_t penalty_value)
{
    result_bool res;
    TreeRegistry &regi = registry(); try
    {
        std::unique_lock<std::mutex> lock(regi.mutex);
        if (!isValidHandle(tree)) {return res; }
        ++res.progress;
        const uint64_t generation = tree.generation;
        const uint32_t index = tree.slot_index;
        if (!regi.initialized || regi.slots[index].tree == nullptr ||
            generation != regi.slots[index].generation) {return res; }
        ++res.progress;

        res.value = regi.slots[index].tree->cache_eviction(sweep, hit_downGrade, penalty_value);
        res.success = true;
    }
    catch(...) {}
    return res;
}

EC result_double cache_hit_rate(TreeHandle_large tree)
{
    result_double res;
    TreeRegistry &regi = registry(); try
    {
        std::unique_lock<std::mutex> lock(regi.mutex);
        if (!isValidHandle(tree)) {return res; }
        ++res.progress;
        const uint64_t generation = tree.generation;
        const uint32_t index = tree.slot_index;
        if (!regi.initialized || regi.slots[index].tree == nullptr ||
            generation != regi.slots[index].generation) {return res; }
        ++res.progress;

        res.value = regi.slots[index].tree->get_cacheHit_rate();
        res.success = true;
    }
    catch(...) {}
    return res;
}

EC result_bool is_backThread_alive(TreeHandle_large tree)
{
    result_bool res;
    TreeRegistry &regi = registry(); try
    {
        std::unique_lock<std::mutex> lock(regi.mutex);
        if (!isValidHandle(tree)) {return res; }
        ++res.progress;
        const uint64_t generation = tree.generation;
        const uint32_t index = tree.slot_index;
        if (!regi.initialized || regi.slots[index].tree == nullptr ||
            generation != regi.slots[index].generation) {return res; }
        ++res.progress;

        res.value = regi.slots[index].tree->get_backThread_alive();
        res.success = true;
    }
    catch(...) {}
    return res;
}




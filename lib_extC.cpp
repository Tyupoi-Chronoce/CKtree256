# include "classBasic.cpp"


# define EC extern "C"


// new handle struct, 8 Bytes generation
EC struct TreeHandle_large
{
    uint64_t generation =0;
    uint32_t slot_index =0; // 0 means invalid slot, so slot_index between [1, capacity]
};

EC struct nodeHandle
{
    uint64_t generation =0;
    uint32_t slot_index =0; // 0 means invalid slot, so slot_index between [1, capacity]
};

EC using Type = CKtree::Type;
EC using node = CKtree::treeNode;

EC const size_t children_size = CKtree::children_size;
EC const size_t HVcache_minSize = CKtree::HVcache_minSize;
EC const uint32_t minCounts_move2cache = CKtree::minCounts_move2cache;

EC struct result_bool
{
    uint8_t progress =0;
    bool value = false;
    bool success = false;
};

EC struct result_data
{
    Type* value = nullptr;
    uint8_t progress =0;
    bool success = false;
};

EC struct result_double
{
    double value = (double)NAN;
    uint8_t progress =0;
    bool success = false;
};

EC struct result_node
{
    node* value = nullptr;
    uint8_t progress =0;
    bool success = false;
};

EC struct path_key
{
    uint8_t *nodePath;
    size_t length;
};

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

    nodeHandle packNodeHandle(uint32_t index=0, uint64_t generation=0)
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

    bool isValidPath(path_key key)
    {return key.nodePath != nullptr && key.length > 0; }

};

EC bool init(size_t max_tree_size=65535)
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

EC TreeHandle_large new_tree(size_t HVcache_size=255, bool auto_cache_eviction=false, bool speedUp_with_fast_stack=true, bool print_debug_info=false)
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

EC result_data get_linkData(TreeHandle_large tree, path_key key, size_t jump_times=1)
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

EC result_bool cache_eviction(TreeHandle_large tree, bool sweep=false, bool hit_downGrade=false, uint8_t penalty_value=8u)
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




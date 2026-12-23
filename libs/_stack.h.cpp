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



// testMain.cpp -- user-maintained experimental entry point.
// DSH's smoke test is now smoke.cpp. This file is intentionally minimal so the
// owner can replace it with their own real-world tests without touching DSH's tests.
#include "classBasic.cpp"

#include <iostream>

int main()
{
    printf("%zd\n", sizeof(CKtree::treeNode::dataP));
    printf("%zd\n", sizeof(CKtree::treeNode::childFP));
    printf("%zd\n", sizeof(CKtree::treeNode::externalRelatedLink_nodePathP));

    CKtree::treeNode node;
    CKtree::Tree256 tree(65535, true, true, true);
    //size_t size = sizeof(node);
    // printf("value\t\tindex\n");
    // for (size_t index =0; index < size; ++index)
    // {
    //     printf("%02x\t\t%d\n", ((uint8_t*)&node)[index], index);
    // }

    uint8_t nodePath[] = {123, 32, 0};
    uint8_t nodePath1[] = {1, 32};
    std::string data = "test";
    std::string data1 = "test1";
    tree.put_data(nodePath, 3, &data);
    tree.put_data(nodePath1, 2, &data1);
    tree.link_node(nodePath, 3, nodePath1, 2);
    //tree.link_node(nodePath1, 2, nodePath, 3);

    for (int i = 0; i < 512; ++i)
    {
        void* dataVTP = (tree.get_linkData(nodePath, 3, i));
        if (dataVTP == nullptr) continue;
        std::string dataT = *(std::string*)dataVTP;
        std::cout << "<data> " << dataT << std::endl;
    }

    return 0;
}

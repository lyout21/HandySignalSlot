#include <iostream>

void run_basic_usage_examples();
void run_connection_types_examples();
void run_lifecycle_examples();

namespace test_advanced {
void run_all_tests();
}

int main()
{
    std::cout << "========================================" << std::endl;
    std::cout << "HandySignalSlot 示例总入口" << std::endl;
    std::cout << "========================================" << std::endl;

    run_basic_usage_examples();
    run_connection_types_examples();
    run_lifecycle_examples();
    test_advanced::run_all_tests();

    std::cout << "\n========================================" << std::endl;
    std::cout << "全部示例执行完成" << std::endl;
    std::cout << "========================================" << std::endl;
    return 0;
}

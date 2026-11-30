#include <iostream>
#include <type_traits>

template <typename T>
inline void print(T&& f)
{
    return f();
}

inline void hello(void)
{
    std::cout << "hello" << std::endl;
}

int main(void)
{
    print<decltype(hello)>(std::move(hello));
    return 0;
}
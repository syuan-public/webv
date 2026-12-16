#include "core/version.h"

#include <iostream>

int main()
{
    std::cout << "webv " << webv::core::version() << '\n';
    return 0;
}

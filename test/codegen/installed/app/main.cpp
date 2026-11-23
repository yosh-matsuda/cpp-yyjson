#include <iostream>
#include "model.hpp"

int main(int argc, char** argv)
{
    if (argc != 2) return 1;
    try
    {
        std::cout << yyjson::write(yyjson::read<fixture::Root>(argv[1]), yyjson::with_validation);
    }
    catch (const yyjson::bad_cast&)
    {
        return 2;
    }
}

// The New Vegas grass compiler. See fallout-nv/README.md.
#include "NewVegas.h"

int main(int argc, char** argv)
{
    return ogc::gamebryo::RunCompiler(NewVegas(), argc, argv);
}

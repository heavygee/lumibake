#include <cstdio>

int main(int argc, char **argv) {
    if (argc < 2) return 2;
    std::fputs(argv[1], stdout);
    std::fputc('\n', stdout);
    return 0;
}

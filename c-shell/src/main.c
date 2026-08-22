#include "input.h"
#include "prompt.h"

#include <stdio.h>

int main(void)
{
    char input[1025];

    init_prompt();

    while (1) {
        print_prompt();

        if (!read_input(input, sizeof(input))) {
            break;
        }
    }

    return 0;
}
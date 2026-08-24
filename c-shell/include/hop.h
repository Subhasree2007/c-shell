#ifndef HOP_H
#define HOP_H

#include <stddef.h>

void init_hop(void);
const char *get_hop_shell_home(void);
const char *get_hop_prev_dir(void);
int execute_hop(int argc, char **argv);

#endif

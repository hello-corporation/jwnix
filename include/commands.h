#ifndef JWNIX_COMMANDS_H
#define JWNIX_COMMANDS_H

int sh_main(int argc, char **argv);
void sh_load_path(void);
int ls(int argc, char **argv);
int cat(int argc, char **argv);
int rm(int argc, char **argv);
int echo(int argc, char **argv);
int cd(int argc, char **argv);
int pwd(int argc, char **argv);
int makedir(int argc, char **argv);
int removedir(int argc, char **argv);
int hostname(int argc, char **argv);
int clear(int argc, char **argv);
int vi_main(int argc, char **argv);
int assemble(int argc, char **argv);
int compile(int argc, char **argv);
int compile_file(const char *input, const char *output);
int lord(int argc, char **argv);
int universe(int argc, char **argv);
int make_main(int argc, char **argv);

#endif

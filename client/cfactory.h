#ifndef __CFFACTORY_H__
#define __CFFACTORY_H__
#include "head.h"

extern struct sockaddr_in ser;
extern Zhuce login_msg;
extern char path[];
void epoll_func(int epfd, int fd, int caozuo, int duxie);
void ssend(int cFd, int epfd, Train_t *ptrain);
int recvCYL(int ffd, void *pbuf, int len);
int one_recv(int fd, Train_t *ptrain);
int get_file_info(char *path, File_info *pfile);
int token_ident(int epfd, int);
#endif

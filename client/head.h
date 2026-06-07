#ifndef __HEAD_H__
#define __HEAD_H__
#include <errno.h>
#include <sys/epoll.h>
#include <netdb.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <pthread.h>
#include <string.h>
#include <fcntl.h>
#include <sys/select.h>
#include <sys/mman.h>
#include <sys/time.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <mysql/mysql.h>
#define ARGS_CHECK(argc,val){if(argc!=val) \
    {printf("error args\n");return -1;}}
#define ERROR_CHECK(ret,retval,funcName){if(ret==retval) \
    {printf("%d:",__LINE__);fflush(stdout);perror(funcName);return -1;}}
#define THREAD_ERROR_CHECK(ret,funcName){if(ret!=0) \
    {printf("%s:%s\n",funcName,strerror(ret));return -1;}}
#define BUFSIZE 10240
#define SPOT_NUM 3
#define SECTION_NUM 10

typedef enum MSG_code{
    LOGIN_PRE=1, LOGIN_NO, LOGIN_POK, LOGIN_Q, LOGIN_OK,
    REGISTER_PRE, REGISTER_NO, REGISTER_POK, REGISTER_Q, REGISTER_OK,
    TOKEN_PLESE,
    OPERATE_Q, OPERATE_NO, OPERATE_OK, 
    LS_Q, LS_OK,
    DOWNLOAD_PRE, DOWNLOAD_POK, DOWNLOAD_Q,
    UPLOAD_PRE, UPLOAD_POK, UPLOAD_OK, UPLOAD_Q,
    DOWN_MORE_PRE, DOWN_MORE_POK
}MSG_code;

typedef struct{
    char name[30];
    char password[100];
    char token[50];
}Zhuce;

typedef struct
{
    int Len;
    int ctl_code;
    char buf[BUFSIZE];
}Train_t;

typedef struct{
    char buf1[100];
    char buf2[200];
}QUR_msg;

typedef struct 
{
    char filename[30];
    int filesize;
    char md5sum[50];
}File_info;

typedef struct{
    int fd;            //客户的打开文件fd
    int state;          //0未下载， 1用普通下载， 2用mmap映射
    char *p;            //mmap的堆区指针
    int pos;            //当前下载的位置
    File_info file;     //文件信息
    struct timeval oldtime;
    struct timeval newtime;
    int eve_len;
    int socketfd;
}CD_info;

typedef struct
{       
    int fd;                 //客户的下载文件fd，用于表示是那个文件             
    int pos;                //在哪里开始下载
    char client_name[30];   //客户姓名
    int code;               //客户下载1请求的code值
    File_info file;         //文件信息
}DQ_buf;

typedef struct
{
    int down_load;          //客户socketfd
    int task_num;           //当前下载了几个文件
    CD_info cdinfo[10];     //发生变化必改状态位
}SD_info;

typedef struct
{
    int fd;
    int state;
    int socketfd;
    int pos;
    char *p;
    char name[30];
    int code;
    File_info file;
}UP_info;

typedef struct{
    struct sockaddr_in sfd_in[SPOT_NUM];//服务器给的多点下载的服务器的地址
    File_info file;
}MQ_buf;
#endif

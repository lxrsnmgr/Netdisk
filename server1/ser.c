#include "head.h"
#include <mysql/mysql.h>
#include <netdb.h>
#include <string.h>
#include <sys/epoll.h>
#include <sys/socket.h>
#define SOCKET_NUM 500
typedef struct
{
    int fd;
    int cfd;
    int number;
    int pos;
    int end;
    int state;
}Task;

typedef struct
{
    int start;
    int end;
    int number;
    char md5sum[50];
}BBQ;

typedef struct
{
    char name[30];
    char password[100];
    char token[50];
}Zhuce;

int sql_connect(MYSQL **conn)
{
    char server[] = "localhost";
    char user[] = "root";
    char password[] = "928362102Mysql!";
    char database[] = "NetDisk";
    *conn = mysql_init(NULL);
    if(!mysql_real_connect(*conn, server, user, password, database, 0, NULL, 0))
    {
        exit(0);
    }
    else
    {
        printf("Success Connect");
    }
    return 0;
}

void epoll_func(int epfd, int fd, int caozuo, int duxie)
{
    struct epoll_event event;
    event.events = duxie;
    event.data.fd = fd;
    epoll_ctl(epfd, caozuo, fd, &event);
}

int recvCYL(int fd, void *pbuf, int len)
{
    char *buf = (char*)pbuf;
    int total = 0, ret;
    while(total < len)
    {
        ret = recv(fd, buf + total, len - total, 0);
        if(ret == 0)
        {
            return -1;
        }
        total += ret;
    }
    return 0;
}

int one_recv(int fd, Train_t *ptrain)
{
    int ret = recvCYL(fd, &ptrain->Len, 4);
    ERROR_CHECK(ret, -1, "client quit");
    ret = recvCYL(fd, &ptrain->ctl_code, 4);
    ERROR_CHECK(ret, -1, "client quit");
    ret = recvCYL(fd, &ptrain->buf, ptrain->Len);
    ERROR_CHECK(ret, -1, "client quit");
    return 0;
}

void disconnect(Task *pk, int epfd)
{
    if(pk->fd > 0)
        close(pk->fd);
    epoll_func(epfd, pk->cfd, EPOLL_CTL_DEL, EPOLLOUT);
    epoll_func(epfd, pk->cfd, EPOLL_CTL_DEL, EPOLLIN);
    printf("已经断开连接\n");
    bzero(pk, sizeof(Task));

}

void add_task(Task *pt, BBQ *pb, int epfd)
{
    char path[100] = {0};
    strcpy(path, DOWN_PATH);
    sprintf(path, "%s%s", path, pb->md5sum);
    pt->fd = open(path, O_RDONLY);
    printf("fd = %d\n", pt->fd);
    lseek(pt->fd, pb->start, SEEK_SET);
    pt->end = pb->end;
    pt->pos = pb->start;
    pt->number = pb->number;
    epoll_func(epfd, pt->cfd, EPOLL_CTL_DEL, EPOLLIN);
    epoll_func(epfd, pt->cfd, EPOLL_CTL_ADD, EPOLLOUT);
    printf("改变成功\n");
}

int math_token(MYSQL *conn, char *name, char *token)
{
    int ret = -1;
    MYSQL_STMT *stmt;
    MYSQL_BIND param[1] = {0};
    MYSQL_BIND result_param[1] = {0};
    char db_token[512] = {0};
    unsigned long db_token_length = 0;

    stmt = mysql_stmt_init(conn);
    if(stmt == NULL)
    {
        fprintf(stderr, "Error 初始化预处理指令: %s\n", mysql_error(conn));
        return -1;
    }

    char *select_sql = "select token from User where name = ? limit 1";
    if(mysql_stmt_prepare(stmt, select_sql, strlen(select_sql)))
    {
        fprintf(stderr, "Error 绑定查询语句: %s\n", mysql_error(stmt));
        goto cleanup;
    }

    memset(param, 0, sizeof(param));
    param[0].buffer_type = MYSQL_TYPE_STRING;
    param[0].buffer = name;
    param[0].buffer_length = strlen(name);

    if(mysql_stmt_bind_param(stmt, param))
    {
        fprintf(stderr, "Error 绑定查询语句: %s\n", mysql_error(stmt));
        goto cleanup;
    }
    if(mysql_stmt_execute(stmt))
    {
        fprintf(stderr, "Error 执行语句: %s\n", mysql_error(stmt));
        goto cleanup;
    }

    memset(result_param, 0, sizeof(result_param));
    result_param[0].buffer_type = MYSQL_TYPE_STRING;
    result_param[0].buffer = db_token;
    result_param[0].buffer_length = sizeof(db_token) - 1;
    result_param[0].length = &db_token_length;

    if(mysql_stmt_bind_result(stmt, result_param))
    {
        goto cleanup;
    }

    int fetch_ret = mysql_stmt_fetch(stmt);
    if(fetch_ret == MYSQL_NO_DATA)
    {
        fprintf(stderr, "Error 用户名%s不存在\n", name);
        goto cleanup;
    }
    else if(fetch_ret != 0)
    {
        fprintf(stderr, "Error 获取结果: %s\n", mysql_stmt_error(stmt));
        goto cleanup;
    }

    if(db_token_length == 0 || strlen(db_token) == 0)
    {
        fprintf(stderr, "Error: 用户%s的token为空\n", name);
        goto cleanup;
    }

    if(strcmp(db_token, token) == 0)
    {
        ret = 0;
        printf("Success: 用户%s的token验证通过\n", name);
    }
    else
    {
        fprintf(stderr, "Error: 用户%s的token不匹配\n", name);
    }

cleanup:
    if(stmt != NULL)
    {
        mysql_stmt_close(stmt);
    }
    return ret;
}

int main()
{
    int socketfd;
    socketfd = socket(AF_INET, SOCK_STREAM, 0);
    ERROR_CHECK(socketfd, -1, "socket");
    struct sockaddr_in ser;
    bzero(&ser, sizeof(ser));
    ser.sin_family = AF_INET;
    ser.sin_port = htons(3001);
    ser.sin_addr.s_addr = inet_addr("0");
    int ret;
    ret = bind(socketfd, (struct sockaddr *)&ser, sizeof(ser));
    ERROR_CHECK(ret, -1, "bind");
    listen(socketfd, 100);

    MYSQL *conn;
    sql_connect(&conn);
    Task task[SOCKET_NUM];
    bzero(task, SOCKET_NUM * sizeof(Task));
    Train_t train;
    Zhuce info;
    BBQ bq;
    int ready_num, i, j;

    int epfd = epoll_create(1);
    struct epoll_event evs[SOCKET_NUM];
    epoll_func(epfd, socketfd, EPOLL_CTL_ADD, EPOLLIN);

    while(1)
    {
        ready_num = epoll_wait(epfd, evs, SOCKET_NUM, -1);
        usleep(1000);
        for(i = 0; i < ready_num; i++)
        {
            if(evs[i].events == EPOLLIN && evs[i].data.fd == socketfd)
            {
                printf("连接请求\n");
                for(j = 0; j < SOCKET_NUM; j++)
                    if(task[j].cfd == 0)
                        break;
                    if(j == SOCKET_NUM)
                    {
                        continue;
                    }
                    task[j].cfd = accept(socketfd, NULL, NULL);
                    task[j].state = 1;
                    epoll_func(epfd, task[j].cfd, EPOLL_CTL_ADD, EPOLLIN);
                    continue;
            }
                for(j = 0; j < SOCKET_NUM; j++)
                {
                    if(evs[i].events == EPOLLIN && evs[i].data.fd == task[i].cfd)
                    {
                        ret = one_recv(task[j].cfd, &train);
                        if(ret == -1)
                        {
                            disconnect(task + j, epfd);
                            break;
                        }
                        if(train.ctl_code == 1)//token认证
                        {
                            printf("token认证\n");
                            memcpy(&info, train.buf, train.Len);
                            ret = math_token(conn, info.name, info.token);
                            printf("ret = %d\n", ret);
                            if(ret == -1)
                                break;
                            else
                                task[j].state = 2;
                            printf("name: %s\ntoken %s\n", info.name, info.token);
                        }
                        else
                        {
                            printf("下载任务发送\n");
                            if(task[j].state != 2)
                            {
                                disconnect(task + j, epfd);
                                break;
                            }
                            memcpy(&bq, train.buf, train.Len);
                            add_task(task + j, &bq, epfd);
                        }
                    }
                    if(evs[i].events == EPOLLOUT && evs[i].data.fd == task[j].cfd)
                    {
                        if(task[j].pos < task[j].end)
                        {
                            ret = read(task[j].fd, train.buf, BUFSIZE);
                            train.Len = ret;
                            train.ctl_code = task[j].number;
                            ret = send(task[j].cfd, &train, train.Len + 8, 0);
                            if(ret == -1)
                                disconnect(task + j, epfd);
                        }
                        else
                        {
                            train.ctl_code = task[j].number;
                            train.Len = 0;
                            send(task[j].cfd, &train, train.Len + 8, 0);
                            printf("第%d段文件下载完成\n", train.ctl_code);
                            disconnect(task +j, epfd);
                        }
                    }
                }
        }

    }
    return 0;
}


#include "../include/factory.h"

int tcpInit(int *pSocketFd, FILE *fp)
{
    char buf[100], ip[20] = {0}, port[10] = {0};
    char *p = NULL;

    //读取解析IP
    if(fgets(buf, sizeof(buf), fp) == NULL)
    {
        perror("读取IP配置错误\n");
        return -1;
    }
    p = strchr(buf, '=');
    if(p == NULL)
    {
        fprintf(stderr, "IP配置格式错误\n");
        return -1;
    }
    p++;
    strncpy(ip, p, sizeof(ip) - 1);
    ip[strcspn(ip, "\n")] = '\0';
    //读取解析端口
    if(fgets(buf, sizeof(buf), fp) == NULL)
    {
        perror("读取端口配置错误\n");
        return -1;
    }
    p = strchr(buf, '=');
    if(p == NULL)
    {
        fprintf(stderr, "端口配置格式错误\n");
        return -1;
    }
    p++;
    strncpy(port, p, sizeof(port) - 1);
    port[strcspn(port, "\n")] = '\0';
    struct in_addr addr;
    if(inet_aton(ip, &addr) == 0)
    {
        fprintf(stderr, "IP地址格式错误:%s\n", ip);
        return -1;
    }
    int port_num = atoi(port);
    if(port_num < 1024 || port_num > 65535)
    {
        fprintf(stderr, "端口号无效（1024~65535）\n");
        return -1;
    }

    int socketFd = socket(AF_INET, SOCK_STREAM, 0);
    ERROR_CHECK(socketFd, -1, "spcket");

    struct sockaddr_in ser;
    bzero(&ser, sizeof(ser));
    ser.sin_family = AF_INET;
    ser.sin_port = htons(port_num);
    ser.sin_addr = addr;

    int ret = bind(socketFd, (struct sockaddr*)&ser, sizeof(ser));
    ERROR_CHECK(ret, -1, "bind");

    ret = listen(socketFd, 100);
    ERROR_CHECK(ret, -1, "listen");

    *pSocketFd = socketFd;
    return 0;
}

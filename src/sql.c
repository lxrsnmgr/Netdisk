#include "../include/sql.h"
#include <complex.h>
#include <math.h>
#include <mysql/field_types.h>
#include <mysql/mysql.h>
#include <mysql/mysql_com.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <threads.h>

int sql_connect(MYSQL **conn)
{
    char server[] = "localhost";
    char user[] = "root";
    char password[] = "928362102Mysql!";
    char database[] = "NetDisk";

    *conn = mysql_init(NULL);
    if(!mysql_real_connect(*conn, server, user, password, database, 3306, NULL, 0))
    {
        perror("mysql_real_connect\n");
        return -1;
    }
    return 0;
}

int find_name(MYSQL *conn, char *name, char *salt)
{
    if(conn == NULL || name == NULL || strlen(name) == 0)
    {
        fprintf(stderr, "find_name: invalid input parameter\n");
        return -1;
    }

    char safe_name[512] = {0};
    char query[1024] = {0};
    mysql_real_escape_string(conn, safe_name, name, strlen(name));

    snprintf(query, sizeof(query), "select salt from User where name = '%s'", safe_name);
    printf("find_name: execute SQL: %s\n", query);

    int ret =  mysql_query(conn, query);
    if(ret != 0)
    {
        fprintf(stderr, "find_name: myqsl_query faild: %s\n", mysql_error(conn));
        return -1;
    }

    MYSQL_RES *res = mysql_store_result(conn);
    if(res == NULL)
    {
        fprintf(stderr, "find_name: mysql_store_result faild: %s\n", mysql_error(conn));
        return -1;
    }

    int row_count = mysql_num_rows(res);
    if(row_count == 0)
    {
        mysql_free_result(res);
        return 0;
    }

    MYSQL_ROW row = mysql_fetch_row(res);
    if(row == NULL || row[0] == NULL || strlen(row[0]) == 0)
    {
        fprintf(stderr, "find_name: user %s has empty salt\n", name);
        mysql_free_result(res);
        return -1;
    }

    if(salt != NULL)
    {
        strncpy(salt, row[0], strlen(row[0]) + 1);
    }

    mysql_free_result(res);
    return 1;
}

void get_salt(char *str)
{
    if(str == NULL || STR_LEN < 3)
    {
        if(str != NULL) str[0] = '\0';
        return;
    }

    str[0] = '$';
    str[1] = '5';
    str[2] = '$';

    for(int i = 3; i < STR_LEN; i++)
    {
        int flag = rand() % 3;
        switch(flag)
        {
            case 0:
                str[i] = rand() % 26 + 'a';
                break;
            case 1:
                str[i] = rand() % 26 + 'A';
                break;
            case 2:
                str[i] = rand() % 10 + '0';
                break;
        }
    }

    str[STR_LEN] = '\0';
    return;
}

void add_file(int code,char *name,File_info *pf)
{
    MYSQL *conn;
    sql_connect(&conn);
    char query[300]="insert into Directory(procode,filename,belongID,filetype,md5sum,filesize) values";
    sprintf(query,"%s(%d,'%s','%s','%s','%s',%d)",query,code,pf->filename,name,
            "f",pf->md5sum,pf->filesize);
//    puts(query);
    int t;
    t=mysql_query(conn,query);
//    if(!t)
//        printf("insert success\n");
    mysql_close(conn);
}

void add_user(MYSQL *conn, char *name, char *salt, char *password)
{
    if(conn == NULL || name == NULL || salt == NULL || password == NULL)
    {
        printf("Error: 空指针参数\n");
        return;
    }

    const char* sql = "insert into User(name, salt, ciphertext) values (?,?,?)";
    MYSQL_STMT *stmt = mysql_stmt_init(conn);
    if(stmt == NULL)
    {
        printf("Error 初始化预处理指令: %s\n", mysql_error(conn));
        return;
    }

    if(mysql_stmt_prepare(stmt, sql, strlen(sql)))
    {
        printf("Error 准备预处理指令: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return;
    }

    MYSQL_BIND params[3];
    memset(params, 0, sizeof(params));

    params[0].buffer_type = MYSQL_TYPE_STRING;
    params[0].buffer = (char *)name;
    params[0].buffer_length = strlen(name);

    params[1].buffer_type = MYSQL_TYPE_STRING;
    params[1].buffer = (char *)salt;
    params[1].buffer_length = strlen(salt);

    params[2].buffer_type = MYSQL_TYPE_STRING;
    params[2].buffer = (char *)password;
    params[2].buffer_length = strlen(password);

    if(mysql_stmt_bind_param(stmt, params))
    {
        printf("Error 绑定参数: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return;
    }

    if(mysql_stmt_execute(stmt))
    {
        printf("Error 执行插入：%s\n", mysql_stmt_error(stmt));
    }else{
        printf("插入成功！\n");
    }

    mysql_stmt_close(stmt);
}

int math_user(MYSQL *conn, char *name, char *password, char *token)
{
    if(conn == NULL || name == NULL || password == NULL || token == NULL)
    {
        printf("Error: 空参数或无效参数!\n");
        return -1;
    }

    int ret = -1;
    MYSQL_STMT *stmt = NULL;
    MYSQL_RES *res = NULL;
    MYSQL_BIND params[1];
    MYSQL_BIND result_params[1];
    char ciphertext[512] = {0};
    unsigned long ciphertext_len = 0;
    
    //查询密码密文
    const char *select_sql = "select ciphertext from User where name = ? limit 1";
    stmt = mysql_stmt_init(conn);
    if(stmt == NULL)
    {
        printf("Error 初始化预处理语句: %s\n", mysql_error(conn));
        return -1;
    }

    //准备查询语句
    if(mysql_stmt_prepare(stmt, select_sql, strlen(select_sql)))
    {
        printf("Error 准备查询语句: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return -1;
    }
    //绑定参数
    memset(params, 0, sizeof(params));
    params[0].buffer_type = MYSQL_TYPE_STRING;
    params[0].buffer = (char *)name;
    params[0].buffer_length = strlen(name);

    if(mysql_stmt_bind_param(stmt, params))
    {
        printf("Error 绑定查询参数；%s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
    }

    //执行查询
    if(mysql_stmt_execute(stmt))
    {
        printf("Error 执行查询参数: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return -1;
    }

    //绑定查询结果
    memset(result_params, 0, sizeof(result_params));
    result_params[0].buffer_type = MYSQL_TYPE_STRING;
    result_params[0].buffer = ciphertext;
    result_params[0].buffer_length = sizeof(ciphertext) - 1;
    result_params[0].length = &ciphertext_len;

    if(mysql_stmt_bind_result(stmt, result_params))
    {
        printf("Error 绑定查询结果: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return -1;
    }
    int fetch_ret = mysql_stmt_fetch(stmt);
    if(fetch_ret == MYSQL_NO_DATA){
        printf("Error: 用户名不存在! \n");
        mysql_stmt_close(stmt);
        return -1;
    }
    else if(fetch_ret != 0){
        printf("Error 获取查询结果: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return -1;
    }

    if(ciphertext_len == 0 || strlen(ciphertext) == 0)
    {
        printf("Error: 该用户密码为空! \n");
        mysql_stmt_close(stmt);
        return -1;
    }

    if(strcmp(ciphertext, password) != 0)
    {
        printf("Error: 密码验证失败! \n");
        mysql_stmt_close(stmt);
        return -1;
    }

    mysql_stmt_close(stmt);
    stmt = mysql_stmt_init(conn);
    if(stmt == NULL)
    {
        printf("Error 初始化更新语句：%s\n", mysql_error(conn));
        return -1;
    }

    const char *update_sql = "update User set token = ? where name = ?";
    if(mysql_stmt_prepare(stmt, update_sql, strlen(update_sql)))
    {
        printf("Error 准备更新语句: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return -1;
    }

    MYSQL_BIND update_params[2];
    memset(update_params, 0, sizeof(update_params));
    update_params[0].buffer_type = MYSQL_TYPE_STRING;
    update_params[0].buffer = (char *)token;
    update_params[0].buffer_length = strlen(token);

    update_params[1].buffer_type = MYSQL_TYPE_STRING;
    update_params[1].buffer = (char *)name;
    update_params[1].buffer_length = strlen(name);

    if(mysql_stmt_bind_param(stmt, update_params))
    {
        printf("Error 绑定更新参数: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return -1;
    }

    if(mysql_stmt_execute(stmt))
    {
        printf("Error 执行更新语句: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return -1;
    }

    my_ulonglong affected_rows = mysql_stmt_affected_rows(stmt);
    if(affected_rows == 0)
    {
        //printf("Warning: Token更新成功但没有行收到影响 \n");
        ret = 0;
    }
    else
    {
        printf("Success: token更新成功 影响行数: %llu\n", affected_rows);
        ret = 0;
    }

    if(stmt != NULL)
    {
        mysql_stmt_close(stmt);
    }

    return ret;
}

int math_token(MYSQL *conn, char *name, char *token)
{
    if(conn == NULL || name == NULL || strlen(name) == 0 || token == NULL || strlen(token) == 0)
    {
        fprintf(stderr, "Error: 空参数或无效参数\n");
        return -1;
    }

    int ret = -1;
    MYSQL_STMT *stmt = NULL;
    MYSQL_BIND params[1];
    MYSQL_BIND result_params[1];
    char db_token[512] = {0};
    unsigned long db_token_len = 0;

    stmt = mysql_stmt_init(conn);
    if(stmt == NULL)
    {
        fprintf(stderr, "Error 初始化预处理语句: %s\n", mysql_error(conn));
        return -1;
    }

    const char *select_sql = "select token from User where name = ? limit 1";
    if(mysql_stmt_prepare(stmt, select_sql, strlen(select_sql)))
    {
        fprintf(stderr, "Error 准备查询语句: %s\n", mysql_stmt_error(stmt));
        goto cleanup;
    }

    memset(params, 0, sizeof(params));
    params[0].buffer_type = MYSQL_TYPE_STRING;
    params[0].buffer = (char *)name;
    params[0].buffer_length = strlen(name);

    if(mysql_stmt_bind_param(stmt, params))
    {
        fprintf(stderr, "Error 绑定参数: %s\n", mysql_stmt_error(stmt));
        goto cleanup;
    }

    if(mysql_stmt_execute(stmt))
    {
        fprintf(stderr, "Error 执行查询：%s\n", mysql_stmt_error(stmt));
        goto cleanup;
    }

    memset(result_params, 0, sizeof(result_params));
    result_params[0].buffer_type = MYSQL_TYPE_STRING;
    result_params[0].buffer = db_token;
    result_params[0].buffer_length = sizeof(db_token) - 1;
    result_params[0].length = &db_token_len;

    if(mysql_stmt_bind_result(stmt, result_params))
    {
        fprintf(stderr, "Error 绑定结果: %s\n", mysql_stmt_error(stmt));
        goto cleanup;
    }

    int fetch_ret = mysql_stmt_fetch(stmt);
    if(fetch_ret == MYSQL_NO_DATA)
    {
        fprintf(stderr, "Error: 用户名%s不存在\n", name);
        goto cleanup;
    }
    else if(fetch_ret != 0)
    {
        fprintf(stderr, "Error 获取结果: %s\n", mysql_stmt_error(stmt));
        goto cleanup;
    }

    if(db_token_len == 0 || strlen(db_token) == 0)
    {
        fprintf(stderr, "Error:用户%s的token为空\n", name);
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

void ls_func(MYSQL *conn, char *name, int code, char *buf)
{
    if(buf == NULL || conn == NULL || name == NULL)
    {
        return;
    }
    buf[0] = '\0';

    MYSQL_STMT *stmt = NULL;
    MYSQL_BIND param[2] = {0};
    MYSQL_BIND result[3] = {0};

    char filetype[128] = {0};
    char filename[256] = {0};
    char filesize[32] = {0};
    unsigned long len_type = 0, len_name = 0, len_size = 0;
    
    stmt = mysql_stmt_init(conn);
    if(!stmt)
    {
        return;
    }

    const char *sql = "select filetype, filename, filesize from Directory where belongID = ? and procode = ?";

    if(mysql_stmt_prepare(stmt, sql, strlen(sql)))
    {
        goto cleanup;
    }

    param[0].buffer_type = MYSQL_TYPE_STRING;
    param[0].buffer = name;
    param[0].buffer_length = strlen(name);

    param[1].buffer_type = MYSQL_TYPE_STRING;
    param[1].buffer = &code;
    mysql_stmt_bind_param(stmt, param);
    if(mysql_stmt_execute(stmt))
    {
        goto cleanup;
    }

    result[0].buffer_type = MYSQL_TYPE_STRING;
    result[0].buffer = filetype;
    result[0].buffer_length = sizeof(filetype);
    result[0].length = &len_type;

    result[1].buffer_type = MYSQL_TYPE_STRING;
    result[1].buffer = filename;
    result[1].buffer_length = sizeof(filename);
    result[1].length = &len_name;

    result[2].buffer_type = MYSQL_TYPE_STRING;
    result[2].buffer = filesize;
    result[2].buffer_length = sizeof(filesize);
    result[2].length = &len_size;

    mysql_stmt_bind_result(stmt, result);
    while(mysql_stmt_fetch(stmt) == 0)
    {
        sprintf(buf + strlen(buf),
                 "%-10s%-20s%10s B\n",
                 filetype, filename, filesize);
    }

cleanup:
    if(stmt)
    {
        mysql_stmt_close(stmt);
    }
}

int math_uoload(MYSQL *conn, File_info* pfile_info, char *name, int code)
{
    int ret = -1;
    MYSQL_STMT *stmt = NULL;
    MYSQL_BIND param[3] = {0};
    MYSQL_BIND result_param[1] = {0};

    int dummy = 0;
    unsigned long len = 0;
    const char *check_file_sql = "select filesize from Directory where procode = ? and belongID = ? and filetype = 'f' and filename = ?";
    stmt = mysql_stmt_init(conn);
    if(!stmt)
    {
        return -1;
    }
    if(mysql_stmt_prepare(stmt, check_file_sql, strlen(check_file_sql)))
    {
        goto cleanup;
    }

    param[0].buffer_type = MYSQL_TYPE_LONG;
    param[0].buffer = &code;
    param[1].buffer_type = MYSQL_TYPE_STRING;
    param[1].buffer = name;
    param[1].buffer_length = strlen(name);
    param[2].buffer_type = MYSQL_TYPE_STRING;
    param[2].buffer = pfile_info->filename;
    param[2].buffer_length = strlen(pfile_info->filename);

    mysql_stmt_bind_param(stmt, param);
    mysql_stmt_execute(stmt);

    result_param[0].buffer_type = MYSQL_TYPE_LONG;
    result_param[0].buffer = &dummy;
    result_param[0].length = &len;
    mysql_stmt_bind_result(stmt, result_param);
    if(mysql_stmt_fetch(stmt) == 0)
    {
        ret = -1;
        goto cleanup;
    }

    mysql_stmt_close(stmt);
    stmt = NULL;

    const char *check_md5_sql = "select filesize from Directory where md5sum = ?";
    stmt = mysql_stmt_init(conn);
    if(!stmt)
    {
        return -1;
    }

    if(mysql_stmt_prepare(stmt, check_md5_sql, strlen(check_md5_sql)))
    {
        goto cleanup;
    }
    MYSQL_BIND md5_param[1] = {0};
    md5_param[0].buffer_type = MYSQL_TYPE_STRING;
    md5_param[0].buffer = pfile_info->md5sum;
    md5_param[0].buffer_length = strlen(pfile_info->md5sum);
    mysql_stmt_bind_param(stmt, md5_param);
    mysql_stmt_execute(stmt);
    mysql_stmt_bind_result(stmt, result_param);

    if(mysql_stmt_fetch(stmt) == 0)
    {
        ret = 1;
    }
    else
    {
        return 0;
    }

    mysql_stmt_close(stmt);
    stmt = NULL;

    if(ret == 1)
    {
        const char *insert_sql = "insert into Directory(procode, filename, belongID, filetype, md5sum, filesize) values(?,?,?,'f', ?, ?)";
        stmt = mysql_stmt_init(conn);
        if(!stmt)
        {
            return -1;
        }
        if(mysql_stmt_prepare(stmt, insert_sql, strlen(insert_sql)))
        {
            goto cleanup;
        }
        MYSQL_BIND insert_param[5] = {0};
        insert_param[0].buffer_type = MYSQL_TYPE_LONG;
        insert_param[0].buffer = &code;
        insert_param[1].buffer_type = MYSQL_TYPE_STRING;
        insert_param[1].buffer = pfile_info->filename;
        insert_param[1].buffer_length = strlen(pfile_info->filename);
        insert_param[2].buffer_type = MYSQL_TYPE_STRING;
        insert_param[2].buffer = name;
        insert_param[2].buffer_length = strlen(name);
        insert_param[3].buffer_type = MYSQL_TYPE_STRING;
        insert_param[3].buffer = pfile_info->md5sum;
        insert_param[3].buffer_length = strlen(pfile_info->md5sum);
        insert_param[4].buffer_type = MYSQL_TYPE_LONG;
        insert_param[4].buffer = &pfile_info->filesize;

        mysql_stmt_bind_param(stmt, insert_param);
        mysql_stmt_execute(stmt);
    }
cleanup:
    if(stmt)
        mysql_stmt_close(stmt);
    return ret;
}

int find_later_code(MYSQL *conn, int cur_code, char *filename, char *name)
{
    int ret = -1;
    MYSQL_STMT *stmt = NULL;
    MYSQL_BIND param[4] = {0};
    MYSQL_BIND result_param[1] = {0};

    int db_code = 0;
    unsigned long len = 0;

    const char *sql = "select code from Directory where procode = ? and belongID = ? and filetype = 'd' and filename = ?";
    
    stmt = mysql_stmt_init(conn);
    if(!stmt)
    {
        goto cleanup;
    }

    if(mysql_stmt_prepare(stmt, sql, strlen(sql)))
    {
        goto cleanup;
    }

    param[0].buffer_type = MYSQL_TYPE_LONG;
    param[0].buffer = &cur_code;
    param[1].buffer_type = MYSQL_TYPE_STRING;
    param[1].buffer = name;
    param[1].buffer_length = strlen(name);
    param[2].buffer_type = MYSQL_TYPE_STRING;
    param[2].buffer = filename;
    param[2].buffer_length = strlen(filename);
    mysql_stmt_bind_param(stmt, param);

    result_param[0].buffer_type = MYSQL_TYPE_LONG;
    result_param[0].buffer = &db_code;
    result_param[0].length = &len;

    mysql_stmt_bind_result(stmt, result_param);
    if(mysql_stmt_execute(stmt))
    {
        goto cleanup;
    }

    if(mysql_stmt_fetch(stmt) == 0)
    {
        ret = db_code;
    }

cleanup:
    if(stmt)
    {
        mysql_stmt_close(stmt);
    }

    return ret;
}

int find_pre_code(MYSQL *conn, char *path, int pcode)
{
    int ret = -1;
    MYSQL_STMT *stmt = NULL;
    MYSQL_BIND param[1] = {0};
    MYSQL_BIND result_param[2] = {0};

    int procode = 0;
    char filename[256] = {0};
    unsigned long len1 = 0, len2 = 0;
    const char *sql = "select procode, filename from Directory where code = ?";
    stmt = mysql_stmt_init(conn);
    if(!stmt)
    {
        goto cleanup;
    }

    if(mysql_stmt_prepare(stmt, sql, strlen(sql)))
    {
        goto cleanup;
    }

    param[0].buffer_type = MYSQL_TYPE_LONG;
    param[0].buffer = &pcode;
    mysql_stmt_bind_param(stmt, param);
    result_param[0].buffer_type = MYSQL_TYPE_LONG;
    result_param[0].buffer = &procode;
    result_param[0].length = &len1;

    result_param[1].buffer_type = MYSQL_TYPE_STRING;
    result_param[1].buffer = filename;
    result_param[1].buffer_length = sizeof(filename);
    result_param[1].length = &len2;

    mysql_stmt_bind_result(stmt, result_param);
    if(mysql_stmt_execute(stmt) != 0)
    {
        goto cleanup;
    }

    if(mysql_stmt_fetch(stmt) == 0)
    {
        strcpy(path, filename);
        ret = procode;
    }

cleanup:
    if(stmt)
    {
        mysql_stmt_close(stmt);
    }

    return ret;
}

int cd_func(MYSQL *conn, Train_t *ptrain, QUR_msg *pqq_msg, char *name, int *pcode)
{
    char tranbuf[200] = {0};
    if(strcmp(pqq_msg->buf2, "..") == 0)
    {
        if(*pcode == 0)
        {
            return -1;
        }
        MYSQL_STMT *stmt = NULL;
        MYSQL_BIND param[2] = {0};
        MYSQL_BIND result[1] = {0};
        int parent_code = 0;
        unsigned long len = 0;

        const char *sql = "select procode from Directory where code = ? and belong = ?";
        stmt = mysql_stmt_init(conn);
        if(!stmt)
        {
            return -1;
        }

        if(mysql_stmt_prepare(stmt, sql, strlen(sql)))
        {
            goto cleanup;
        }

        param[0].buffer_type = MYSQL_TYPE_LONG;
        param[0].buffer = pcode;
        param[1].buffer_type = MYSQL_TYPE_STRING;
        param[1].buffer = name;
        param[1].buffer_length = strlen(name);
        mysql_stmt_bind_param(stmt, param);
        
        result[0].buffer_type = MYSQL_TYPE_LONG;
        result[0].buffer = &parent_code;
        result[0].length = &len;

        mysql_stmt_bind_result(stmt, result);

        if(mysql_stmt_execute(stmt))
        {
            goto cleanup;
        }

        if(mysql_stmt_fetch(stmt) != 0)
        {
            mysql_stmt_close(stmt);
            return -1;
        }
        *pcode = parent_code;

cleanup:
        if(stmt)
        {
            mysql_stmt_close(stmt);
        }
    }

    else if(*pqq_msg->buf2 == '/')
    {
        int ret, code = 0;
        char *pcur, *pre;
        pcur = pre = pqq_msg->buf2 + 1;
        while(*pcur != 0)
        {
            while(*pcur != '/' && *pcur != 0)
            {
                pcur++;
            }
            if(*pcur != 0)
            {
                *pcur = 0;
                pcur++;
            }
            if(*pre != 0)
            {
                ret = find_later_code(conn, code, pre, name);
                if(ret == -1)
                {
                    return -1;
                }
                code = ret;
                pre = pcur;
            }
        }
        *pcode = code;
    }
    else
    {
        int ret = find_later_code(conn, *pcode, pqq_msg->buf2, name);
        if(ret == -1)
        {
            return -1;
        }
        *pcode = ret;
    }

    int ret;
    node head, *pnew = (node*)calloc(1, sizeof(node)), *q;
    head.next = 0;
    ret = find_pre_code(conn, pnew->path, *pcode);
    while(ret != -1)
    {
        pnew->next = head.next;
        head.next = pnew;
        pnew = (node *)calloc(1, sizeof(node));
        ret = find_pre_code(conn, pnew->path, ret);
    }

    strcpy(tranbuf, "/");
    pnew = head.next;
    if(pnew)
    {
        *tranbuf = 0;
    }
    while(NULL != pnew)
    {
        sprintf(tranbuf, "%s/%s", tranbuf, pnew->path);
        q = pnew;
        pnew = pnew->next;
        free(q);
    }

    bzero(pqq_msg, sizeof(QUR_msg));
    sprintf(pqq_msg->buf1, "%d", *pcode);
    strcpy(pqq_msg->buf2, tranbuf);
    ptrain->Len = sizeof(QUR_msg);
    ptrain->ctl_code = OPERATE_OK;
    memcpy(ptrain->buf, pqq_msg, ptrain->Len);

    return 0;
}

int find_later_file(MYSQL *conn, int cur_code, char *filename, char *name)
{
    int ret = -1;
    MYSQL_STMT *stmt = NULL;
    MYSQL_BIND param[3] = {0};
    MYSQL_BIND result_param[1] = {0};

    int db_code = 0;
    unsigned long len = 0;

    const char *sql = "select code from Directory where procode = ? and belongID = ? and filename = ?";
    stmt = mysql_stmt_init(conn);
    if(!stmt)
    {
        goto cleanup;
    }

    if(mysql_stmt_prepare(stmt, sql, strlen(sql)))
    {
        goto cleanup;
    }

    param[0].buffer_type = MYSQL_TYPE_LONG;
    param[0].buffer = &cur_code;
    param[1].buffer_type = MYSQL_TYPE_STRING;
    param[1].buffer = name;
    param[1].buffer_length = strlen(name);
    param[2].buffer_type = MYSQL_TYPE_STRING;
    param[2].buffer = filename;
    param[2].buffer_length = strlen(filename);

    mysql_stmt_bind_param(stmt, param);
    if(mysql_stmt_execute(stmt) != 0)
    {
        goto cleanup;
    }
    result_param[0].buffer_type = MYSQL_TYPE_LONG;
    result_param[0].buffer = &db_code;
    result_param[0].length = &len;
    mysql_stmt_bind_result(stmt, result_param);

    if(mysql_stmt_fetch(stmt) == 0)
    {
        ret = db_code;
    }
cleanup:
    if(stmt)
    {
        mysql_stmt_close(stmt);
    }
    return ret;
}

int delete_file(MYSQL *conn, int code, char *name)
{
    MYSQL_STMT *stmt = NULL;
    MYSQL_BIND param[2] = {0};
    int has_chile = 0;

    const char *check_sql = "select * from Directory where procode = ? and belongID = ?";
    stmt = mysql_stmt_init(conn);
    if(!stmt)
    {
        return -1;
    }

    if(mysql_stmt_prepare(stmt, check_sql, strlen(check_sql)))
    {
        goto cleanup;
    }

    param[0].buffer_type = MYSQL_TYPE_LONG;
    param[0].buffer = &code;
    param[1].buffer_type = MYSQL_TYPE_STRING;
    param[1].buffer = name;
    param[1].buffer_length = strlen(name);

    mysql_stmt_bind_param(stmt, param);
    mysql_stmt_execute(stmt);

    if(mysql_stmt_fetch(stmt) == 0)
    {
        has_chile = 1;
    }
    mysql_stmt_close(stmt);
    stmt = NULL;
    if(has_chile)
    {
        return -1;
    }

    const char *del_sql = "delete from Directory where code = ?";
    stmt = mysql_stmt_init(conn);
    if(!stmt)
    {
        return -1;
    }

    if(mysql_stmt_prepare(stmt, del_sql, strlen(del_sql)))
    {
        goto cleanup;
    }

    MYSQL_BIND del_param[1] = {0};
    del_param[0].buffer_type = MYSQL_TYPE_LONG;
    del_param[0].buffer = &code;

    mysql_stmt_bind_param(stmt, del_param);
    if(mysql_stmt_execute(stmt))
    {
        printf("delete success, delete row=%ld\n", (long)mysql_stmt_affected_rows(stmt));
    }
cleanup:
    if(stmt)
    {
        mysql_stmt_close(stmt);
    }
    return 0;
}

//ptrain用来装车，cd成功车上有货，失败没装，其他都是len为零操作成功的小火车
//qqmsg有操作和内容，name是client name，pcode是client上的code地址
int operate_func(MYSQL *conn, Train_t *ptrain, QUR_msg *pqq_msg, char *name, int *pcode)
{
    //处理mkdir命令
    if(strcmp(pqq_msg->buf1, "mkdir") == 0)
    {
        MYSQL_STMT *stmt = NULL;
        MYSQL_BIND param[3] = {0};
        int is_exist = 0;//标记文件是否已存在
        const char *check_sql = "select * from Directory where procode = ? and filename = ? and belongID =?";
        stmt = mysql_stmt_init(conn);
        if(!stmt)
        {
            return -1;
        }

        if(mysql_stmt_prepare(stmt, check_sql, strlen(check_sql)))
        {
            goto cleanup;
        }

        param[0].buffer_type = MYSQL_TYPE_LONG;
        param[0].buffer = pcode;
        param[1].buffer_type = MYSQL_TYPE_STRING;
        param[1].buffer = pqq_msg->buf2;
        param[1].buffer_length = strlen(pqq_msg->buf2);
        param[2].buffer_type = MYSQL_TYPE_STRING;
        param[2].buffer = name;
        param[2].buffer_length = strlen(name);

        mysql_stmt_bind_param(stmt, param);
        mysql_stmt_execute(stmt);
        if(mysql_stmt_fetch(stmt) == 0)
        {
            is_exist = 1;
        }

        const char *insert_sql = "insert into Directory(procode, filename, belongID, filetype) values(?,?,?,?)";
        stmt = mysql_stmt_init(conn);
        if(!stmt)
        {
            return -1;
        }
        if(mysql_stmt_prepare(stmt, insert_sql, strlen(insert_sql)))
        {
            goto cleanup;
        }

        MYSQL_BIND insert_param[4] = {0};
        char type = 'd';

        insert_param[0].buffer_type = MYSQL_TYPE_LONG;
        insert_param[0].buffer = &pcode;
        insert_param[1].buffer_type = MYSQL_TYPE_STRING;
        insert_param[1].buffer = pqq_msg->buf2;
        insert_param[1].buffer_length = strlen(pqq_msg->buf2);
        insert_param[2].buffer_type = MYSQL_TYPE_STRING;
        insert_param[2].buffer = name;
        insert_param[2].buffer_length = strlen(name);
        insert_param[3].buffer_type = MYSQL_TYPE_STRING;
        insert_param[3].buffer = &type;
        insert_param[3].buffer_length = 1;

        mysql_stmt_bind_param(stmt, insert_param);
        if(mysql_stmt_execute(stmt) == 0)
        {
            printf("insert success\n");
        }
        ptrain->Len = 0;
        ptrain->ctl_code = OPERATE_OK;

cleanup:
        if(stmt)
        {
            mysql_stmt_close(stmt);
        }

        return 0;
    }
    //处理cd命令
    else if(strcmp(pqq_msg->buf1, "cd") == 0)
    {
        int ret = cd_func(conn, ptrain, pqq_msg, name, pcode);
        return (ret == -1) ? -1 : 0;
    }
    //处理rm命令
    else if(strcmp(pqq_msg->buf1, "rm") == 0)
    {
        int ret = find_later_file(conn, *pcode, pqq_msg->buf2, name);
        if(ret == -1)
        {
            return -1;
        }
        ret = delete_file(conn, ret, name);
        if(ret == -1)
        {
            return -1;
        }

        ptrain->Len = 0;
        ptrain->ctl_code = OPERATE_OK;
        return 0;
    }
    ptrain->Len = 0;
    ptrain->ctl_code = OPERATE_NO;
    return -1;
}

int find_file_info(MYSQL *conn, File_info *pfile_info, char *name, int code)
{
    int ret = -1;
    MYSQL_STMT *stmt = NULL;
    MYSQL_BIND param[3] = {0};
    MYSQL_BIND result_param[2] = {0};

    int db_filesize = 0;
    char db_md5sum[256] = {0};
    unsigned long len1 = 0, len2 = 0;
    const char *sql = "select filesize, md5sum from Directory where procode = ? and belongID = ? and filetype = 'f' and filename = ?";
    stmt = mysql_stmt_init(conn);
    if(!stmt)
    {
        goto cleanup;
    }
    if(mysql_stmt_prepare(stmt, sql, strlen(sql)))
    {
        goto cleanup;
    }

    param[0].buffer_type = MYSQL_TYPE_LONG;
    param[0].buffer = &code;
    param[1].buffer_type = MYSQL_TYPE_STRING;
    param[1].buffer = name;
    param[1].buffer_length = strlen(name);
    param[2].buffer_type = MYSQL_TYPE_STRING;
    param[2].buffer = pfile_info->filename;
    param[2].buffer_length = strlen(pfile_info->filename);
    mysql_stmt_bind_param(stmt, param);
    if(mysql_stmt_execute(stmt) != 0)
    {
        goto cleanup;
    }
    result_param[0].buffer_type = MYSQL_TYPE_LONG;
    result_param[0].buffer = &db_filesize;
    result_param[0].length = &len1;
    result_param[1].buffer_type = MYSQL_TYPE_STRING;
    result_param[1].buffer = db_md5sum;
    result_param[1].buffer_length = sizeof(db_md5sum);
    result_param[1].length = &len2;
    mysql_stmt_bind_result(stmt, result_param);

    if(mysql_stmt_fetch(stmt) == 0)
    {
        pfile_info->filesize = db_filesize;
        strcpy(pfile_info->md5sum, db_md5sum);
        ret = 0;
    }

cleanup:
    if(stmt)
    {
        mysql_stmt_close(stmt);
    }

    return ret;
}

int get_mqbuf(MYSQL *conn, MQ_buf *pf)
{
    int ret = -1;
    MYSQL_STMT *stmt = NULL;
    MYSQL_BIND param[1] = {0};
    MYSQL_BIND result_param[2] = {0};

    char db_ip[64] = {0};
    char db_port[16] = {0};
    unsigned long len_ip = 0, len_post = 0;
    int i = 0;
    const char *sql = "select ip, port from Server_info where md5sum = ?";
    stmt = mysql_stmt_init(conn);
    if(!stmt)
    {
        goto cleanup;
    }

    if(mysql_stmt_prepare(stmt, sql, strlen(sql)))
    {
        goto cleanup;
    }

    param[0].buffer_type = MYSQL_TYPE_STRING;
    param[0].buffer = pf->file.md5sum;
    param[0].buffer_length = strlen(pf->file.md5sum);

    mysql_stmt_bind_param(stmt, param);

    if(mysql_stmt_execute(stmt) != 0)
    {
        goto cleanup;
    }
    result_param[0].buffer_type = MYSQL_TYPE_STRING;
    result_param[0].buffer = db_ip;
    result_param[0].buffer_length = sizeof(db_ip);
    result_param[0].length = &len_ip;
    result_param[1].buffer_type = MYSQL_TYPE_STRING;
    result_param[1].buffer = db_port;
    result_param[1].buffer_length = sizeof(db_port);
    result_param[1].length = &len_post;
    mysql_stmt_bind_result(stmt, result_param);


    while(mysql_stmt_fetch(stmt) == 0)
    {
        pf->sfd_in[i].sin_family = AF_INET;
        pf->sfd_in[i].sin_port = htons(atoi(db_port));
        pf->sfd_in[i].sin_addr.s_addr = inet_addr(db_ip);
        i++;
        if(i == SPOT_NUM)
            break;
    }
cleanup:
    if(stmt)
        mysql_stmt_close(stmt);
    return i > 0 ? 0 : -1;
}

void Llog(MYSQL *conn, const char *action, const char *name, const char *ip, const char *result)
{
    if(conn == NULL || mysql_ping(conn) != 0)
    {
        fprintf(stderr, "Llog error: 数据库连接无效\n");
        return;
    }

    const char *safe_action = (action == NULL) ? "unknown" : action;
    const char *safe_name = (name == NULL) ? "unknown" : name;
    const char *safe_ip = (ip == NULL) ? "unknown" : ip;
    const char *safe_result = (result == NULL) ? "unknown" : result;

    MYSQL_STMT *stmt = mysql_stmt_init(conn);
    if(stmt == NULL)
    {
        fprintf(stderr, "Llog error: 初始化预处理语句失败: %s\n", mysql_error(conn));
        return;
    }

    const char *sql_template = "insert into Login(optype, username, conn_info, op_result) values(?, ?, ?, ?)";
    if(mysql_stmt_prepare(stmt, sql_template, strlen(sql_template)) != 0)
    {
        fprintf(stderr, "Llog error: 准备SQL语句失败: %s\n", mysql_error(conn));
        mysql_stmt_close(stmt);
        return;
    }

    MYSQL_BIND params[4];
    memset(params, 0, sizeof(params));

    params[0].buffer_type = MYSQL_TYPE_STRING;
    params[0].buffer = (char *)safe_action;
    params[0].buffer_length = strlen(safe_action);

    params[1].buffer_type = MYSQL_TYPE_STRING;
    params[1].buffer = (char *)safe_name;
    params[1].buffer_length = strlen(safe_name);

    params[2].buffer_type = MYSQL_TYPE_STRING;
    params[2].buffer = (char *)safe_ip;
    params[2].buffer_length = strlen(safe_ip);
    
    params[3].buffer_type = MYSQL_TYPE_STRING;
    params[3].buffer = (char *)safe_result;
    params[3].buffer_length = strlen(safe_result);

    if(mysql_stmt_bind_param(stmt, params) != 0)
    {
        fprintf(stderr, "Llog error: 绑定参数失败: %s\n", mysql_error(conn));
        mysql_stmt_close(stmt);
        return;
    }

    if(mysql_stmt_execute(stmt) != 0)
    {
        fprintf(stderr, "Llog error: 插入日志失败: %s\n", mysql_error(conn));
    }

    mysql_stmt_close(stmt);
}

void Olog(MYSQL *conn, const char *name, const char *action, const char *ip, const char *result)
{
    if(conn == NULL || name == NULL || strlen(name) == 0 || action == NULL || strlen(action) == 0 || ip == NULL || strlen(ip) == 0 || result == NULL || strlen(result) == 0)
    {
        fprintf(stderr, "Olog Error: 空参数或无效参数! \n");
        return;
    }

    MYSQL_STMT *stmt = NULL;
    const char *insert_sql = "insert into Operate(username, op_type, op_object, success) values (?, ?, ?, ?)";
    stmt = mysql_stmt_init(conn);
    if(stmt == NULL)
    {
        fprintf(stderr, "Olog Error: 初始化预处理语句失败:%s\n", mysql_error(conn));
        return;
    }

    if(mysql_stmt_prepare(stmt, insert_sql, strlen(insert_sql)))
    {
        fprintf(stderr, "Olog Error:准备插入语句失败:%s\n", mysql_stmt_error(stmt));
        goto cleanup;
    }

    MYSQL_BIND params[4];
    memset(params, 0, sizeof(params));
    params[0].buffer_type = MYSQL_TYPE_STRING;
    params[0].buffer = (char *)name;
    params[0].buffer_length = strlen(name);

    params[1].buffer_type = MYSQL_TYPE_STRING;
    params[1].buffer = (char *)action;
    params[1].buffer_length = strlen(action);

    params[2].buffer_type = MYSQL_TYPE_STRING;
    params[2].buffer = (char *)ip;
    params[2].buffer_length = strlen(ip);

    params[3].buffer_type = MYSQL_TYPE_STRING;
    params[3].buffer = (char *)result;
    params[3].buffer_length = strlen(result);

    if(mysql_stmt_bind_param(stmt, params))
    {
        fprintf(stderr, "Olog Error: 绑定参数失败: %s\n", mysql_stmt_error(stmt));
        goto cleanup;
    }

    if(mysql_stmt_execute(stmt))
    {
        fprintf(stderr, "Olog Error: 执行插入失败: %s\n", mysql_stmt_error(stmt));
        goto cleanup;
    }

    my_ulonglong affected_rows = mysql_stmt_affected_rows(stmt);
    if(affected_rows == 1)
    {
        printf("Olog Success: 操作日志插入成功\n");
    }
    else
    {
        fprintf(stderr, "Olog Warning: 插入成功但无行收到影响\n");
    }

cleanup:
    if(stmt != NULL)
    {
        mysql_stmt_close(stmt);
    }
}


#ifndef TLS_SERVER_H
#define TLS_SERVER_H

#include<sys/socket.h>
#include<netinet/in.h>
#include<arpa/inet.h>
#include<unistd.h>
#include<openssl/ssl.h>
#include<openssl/err.h>
#include <fcntl.h>

typedef struct {
    SSL_CTX* ctx;
    int listen_fd;
} TLSServer;

TLSServer* tlServerInit(int port, const char* cert, const char* key);
SSL* tlsServerAccept(TLSServer* server, int* clientFd);
void tlsServerCleanup(TLSServer* server);
void setNonBlock(int fd);
int alpn_select_cb(SSL *ssl, const unsigned char **out, unsigned char *outlen,const unsigned char *in, unsigned int inlen, void *arg); 

#endif
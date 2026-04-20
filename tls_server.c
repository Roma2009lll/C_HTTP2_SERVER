#include"tls_server.h"

TLSServer* tlServerInit(int port, const char* cert, const char* key){
    SSL_load_error_strings();
    OpenSSL_add_all_algorithms();
    const SSL_METHOD* method = TLS_server_method();
    SSL_CTX* mainCtx = SSL_CTX_new(method);
    if (mainCtx==NULL) {
        return NULL;
    }
    SSL_CTX_set_alpn_select_cb(mainCtx, alpn_select_cb, NULL);
    if (SSL_CTX_use_certificate_file(mainCtx, cert, SSL_FILETYPE_PEM) <= 0) {
        SSL_CTX_free(mainCtx);
        return NULL;
    }
    if (SSL_CTX_use_PrivateKey_file(mainCtx, key, SSL_FILETYPE_PEM) <= 0) {
        SSL_CTX_free(mainCtx);
        return NULL;
    }
    if (!SSL_CTX_check_private_key(mainCtx)) {
        SSL_CTX_free(mainCtx);
        return NULL;
    }
    int mainSocket = socket(AF_INET, SOCK_STREAM, 0);
    if (mainSocket < 0) {
        SSL_CTX_free(mainCtx);
        return NULL;
    }
    int opt = 1;
    setsockopt(mainSocket, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    setNonBlock(mainSocket);
    struct sockaddr_in addr = {
        .sin_family = AF_INET,
        .sin_port = htons(port),
        .sin_addr.s_addr = INADDR_ANY
    };
    int bindRes = bind(mainSocket, (struct sockaddr*)&addr, sizeof(addr));
    if (bindRes < 0) {
        SSL_CTX_free(mainCtx);
        close(mainSocket);
        return NULL;
    }
    listen(mainSocket, SOMAXCONN);
    TLSServer* mainS = (TLSServer*)malloc(sizeof(TLSServer));
    if (mainS == NULL) {
        close(mainSocket);
        SSL_CTX_free(mainCtx);
        return NULL;
    }
    mainS->ctx = mainCtx;
    mainS->listen_fd = mainSocket;
    return mainS;
}

SSL* tlsServerAccept(TLSServer* server, int* clientFd){
    struct sockaddr_in clientAddr;
    socklen_t len=sizeof(clientAddr);
    *clientFd=accept(server->listen_fd,(struct sockaddr*)&clientAddr,&len);
    if(*clientFd<0){
        if (errno == EAGAIN || errno == EWOULDBLOCK){
            return NULL;
        }
        return NULL;
    }
    setNonBlock(*clientFd);
    SSL* newClient=SSL_new(server->ctx);
    SSL_set_fd(newClient,*clientFd);
    int sslAccept=SSL_accept(newClient);
    if(sslAccept<=0){
        int err=SSL_get_error(newClient,sslAccept);
        if(err == SSL_ERROR_WANT_READ || err == SSL_ERROR_WANT_WRITE){
            return newClient;
        }
        SSL_free(newClient);
        close(*clientFd);
        *clientFd = -1;
        return NULL;
    }
    const unsigned char *alpn_protocol = NULL;
    unsigned int alpn_len = 0;
    SSL_get0_alpn_selected(newClient, &alpn_protocol, &alpn_len);
    return newClient;
}

void tlsServerCleanup(TLSServer* server){
    if (server == NULL) {
        return;
    }
    if (server->listen_fd >= 0) {
        close(server->listen_fd);
    }
    if (server->ctx != NULL) {
        SSL_CTX_free(server->ctx);
    }
    free(server);
}

void setNonBlock(int fd){
    int flags=fcntl(fd,F_GETFL,0);
    fcntl(fd,F_SETFL,flags|O_NONBLOCK);
}

int alpn_select_cb(SSL *ssl, const unsigned char **out, unsigned char *outlen, const unsigned char *in, unsigned int inlen, void *arg){
    unsigned int i = 0;
    while (i < inlen) {
        unsigned char len = in[i]; 
        i++;
        if (len == 2 && memcmp(&in[i], "h2", 2) == 0) {
            *out = (const unsigned char*)&in[i]; 
            *outlen = 2;                        
            return SSL_TLSEXT_ERR_OK; 
        }
        i += len; 
    }
    return SSL_TLSEXT_ERR_NOACK;
}
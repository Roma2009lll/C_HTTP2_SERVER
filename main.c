#include"http2_connection.h"
#include"http2_frame.h"
#include"tls_server.h"
#include <pthread.h>

#define PORT 8443

void* threadF(void* lparam);

int main(int argc,char** argv){
    if(argc<3){
        return 1;
    }
    TLSServer* mainServer;
    SSL* serverOdj;
    int serverFd;
    mainServer= tlServerInit(PORT,argv[1],argv[2]);
    printf("Server was initializated\n");
    while(1){
        int clientFd=-1;
        SSL* clientObj=tlsServerAccept(mainServer,&clientFd);
        if(clientObj!=NULL){
            HTTP2Connection* newCon=connectionCreate(clientObj,clientFd);
            pthread_t newThread;
            if((pthread_create(&newThread,NULL,threadF,newCon))==0){
                pthread_detach(newThread);
            }else{
                printf("Error in threading\n");
                closeConnection(newCon);
            }
        }else{
           usleep(1000);
        }
    }
    tlsServerCleanup(mainServer);
    return 0;
}

void* threadF(void* lparam){
    HTTP2Connection* threadCon=(HTTP2Connection*)lparam;
    if(handleConnection(threadCon)){
        printf("Doing new connection\n");
    }else{
        printf("Client disconnected(not error)\n");
        return NULL;
    }
    closeConnection(threadCon);
    return NULL;
}
#ifndef HTTP2_CONNECTION_H
#define HTTP2_CONNECTION_H
#define MAX_STREAMS 100
#define WINDOW_SIZE 65535

#include"http2_frame.h"
#include"tls_server.h"
#include<stdbool.h>

typedef enum{
    prefaceReceived=0,
    settingsSent=1,
    settingsAcked=2
}STATE;

typedef struct {
    SSL* ssl;
    int clientFd;
    uint32_t maxConcurrentStreams;
    uint32_t initialWindowSize;
    STATE state;
} HTTP2Connection;

HTTP2Connection* connectionCreate(SSL* ssl,int fd);
bool handleConnection(HTTP2Connection* con);
void closeConnection(HTTP2Connection* con);
bool isHTTP2(HTTP2Connection* con);
void sendSettingFrame(HTTP2Connection* con);
void handleSettingFrame(HTTP2Frame* frame,HTTP2Connection* con);
void handleHeaderFrame(HTTP2Frame* frame,HTTP2Connection* con);
void sendResponce(HTTP2Connection* con,HTTP2Frame* frame);
void sendFrame(HTTP2Connection* con,HTTP2Frame* frame,int bufSize);
void handlePingFrame(HTTP2Frame* frame, HTTP2Connection* con);

#endif
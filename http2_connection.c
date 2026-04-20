#include"http2_connection.h"

HTTP2Connection* connectionCreate(SSL* ssl,int fd){
    HTTP2Connection* newConnection=(HTTP2Connection*)malloc(sizeof(HTTP2Connection));
    if(newConnection==NULL){
        return NULL;
    }
    newConnection->ssl=ssl;
    newConnection->clientFd=fd;
    newConnection->maxConcurrentStreams=MAX_STREAMS;
    newConnection->initialWindowSize=WINDOW_SIZE;
    newConnection->state=prefaceReceived;
    return newConnection;
} 

bool isHTTP2(HTTP2Connection* con){
    char buffer[24];
    const char* magicLine="PRI * HTTP/2.0\r\n\r\nSM\r\n\r\n";
    int totalRead=0;
    while(totalRead<24){
        int bytes=SSL_read(con->ssl,buffer+totalRead,24-totalRead);
        if(bytes>0){
            totalRead+=bytes;
        }else{
            int err=SSL_get_error(con->ssl,bytes);
            if(err == SSL_ERROR_WANT_READ || err == SSL_ERROR_WANT_WRITE){
                usleep(1000);
                continue;
            }else{
                return false;
            }
        }
    }
    return(memcmp(buffer,magicLine,24)==0);
}

void sendSettingFrame(HTTP2Connection* con){
    HTTP2Frame* settingFrame=createSettingsFrame(NULL,0);
    if(settingFrame==NULL){
        return;
    }
    sendFrame(con,settingFrame,9);
    con->state=settingsSent;
    free(settingFrame);
}

bool handleConnection(HTTP2Connection* con){
    if(!isHTTP2(con)){
        return false;
    }
    sendSettingFrame(con);
    while(1){
        uint8_t header[9];
        uint8_t* frameBuffer;
        int totalWrite0=0;
        while(totalWrite0<9){
            int bytes=SSL_read(con->ssl,header+totalWrite0,9-totalWrite0);
            if(bytes>0){
                totalWrite0+=bytes;
            }else{
                int err=SSL_get_error(con->ssl,bytes);
                if (err == SSL_ERROR_WANT_READ || err == SSL_ERROR_WANT_WRITE) {
                    usleep(1000);
                    continue;
                }else{
                    return false;
                }

            }
        }
        HTTP2Frame* tempForLen=parseFrame(header,9);
        if(tempForLen==NULL){
            return false;
        }
        uint32_t len=tempForLen->length;
        frameBuffer=(uint8_t*)malloc(sizeof(uint8_t)*(9+len));
        if(frameBuffer==NULL){
            return false;
        }
        int offset=0;
        memcpy(frameBuffer,header,9);
        offset+=9;
        int totalWrite=0;
        while(totalWrite<len){
            int bytes=SSL_read(con->ssl,frameBuffer+offset,len-totalWrite);
            if(bytes>0){
                totalWrite+=bytes;
                offset+=bytes;
            }else{
                int err=SSL_get_error(con->ssl,bytes);
                if(err == SSL_ERROR_WANT_READ || err == SSL_ERROR_WANT_WRITE){
                    usleep(1000);
                    continue;
                }else{
                    free(frameBuffer);
                    freeFrame(tempForLen);
                    return false;
                }
            }
        }
        HTTP2Frame* frameToRead=parseFrame(frameBuffer,offset);
        free(frameBuffer);
        freeFrame(tempForLen);
        if(frameToRead==NULL){
            continue;
        }
        switch (frameToRead->type) {
          case HTTP2_FRAME_SETTINGS:
          handleSettingFrame(frameToRead, con);
          break;
          case HTTP2_FRAME_PING:
          handlePingFrame(frameToRead, con);
          break;
          case HTTP2_FRAME_HEADERS:
          handleHeaderFrame(frameToRead, con);
          break;
          case HTTP2_FRAME_DATA:
          case HTTP2_FRAME_WINDOW_UPDATE:
          break;
          case HTTP2_FRAME_GOAWAY:
          freeFrame(frameToRead);
          return false; 
          default:
          break;
        }
    freeFrame(frameToRead);
   }
}

void handleSettingFrame(HTTP2Frame* frame,HTTP2Connection* con){
    if(frame->flags&0x01){
        con->state=settingsSent;
        return;
    }
    for(int i=0;i<frame->length;i+=6){
        uint32_t id=(frame->payload[i] << 8) | frame->payload[i+1];
        uint32_t value = (frame->payload[i+2] << 24) | (frame->payload[i+3] << 16) | (frame->payload[i+4] << 8) | frame->payload[i+5];
        switch (id) {
        case 0x03:
        con->maxConcurrentStreams=value;
        break;
        case 0x04:
        con->initialWindowSize=value;
        break;
        default:
            break;
        }
    }
    HTTP2Frame frame0={
            .payload=NULL,
            .payload_capacity=0,
            .type=HTTP2_FRAME_SETTINGS,
            .flags=0x01,
            .stream_id=0
    };
    sendFrame(con,&frame0,9);
    
}

void handleHeaderFrame(HTTP2Frame* frame,HTTP2Connection* con){
    if(frame->stream_id==0){
        return;
    }
    printf("New request\n");
    sendResponce(con,frame);
}

void sendResponce(HTTP2Connection* con,HTTP2Frame* frame){
    uint8_t hpack_payload[] = {
        0x88,                  
        0x0f, 0x10,             
        0x09,                   
        't','e','x','t','/','h','t','m','l'
    };
    uint32_t hpack_len = sizeof(hpack_payload);
    HTTP2Frame headersFrame = {
        .length = hpack_len,
        .type = HTTP2_FRAME_HEADERS,
        .flags = 0x04,
        .stream_id = frame->stream_id,
        .payload = hpack_payload,
        .payload_capacity = hpack_len
    };
    sendFrame(con,&headersFrame,9);
    const char* html = "<!DOCTYPE html><html><body><h1>Hello HTTP/2!</h1></body></html>";
    uint32_t html_len = strlen(html);
    HTTP2Frame dataFrame = {
        .length = html_len,
        .type = HTTP2_FRAME_DATA,
        .flags = HTTP2_FLAG_END_STREAM, 
        .stream_id = frame->stream_id,
        .payload = (uint8_t*)html,
        .payload_capacity = html_len
    };
    sendFrame(con,&dataFrame,9);
}

void sendFrame(HTTP2Connection* con,HTTP2Frame* frame,int bufSize){
    uint8_t buffer[bufSize];
    serializeFrame(frame,buffer);
    int totalWrite0=0;
        while(totalWrite0<bufSize){
            int bytes=SSL_write(con->ssl,buffer+totalWrite0,bufSize-totalWrite0);
            if(bytes>0){
                totalWrite0+=bytes;
            }else{
                int err=SSL_get_error(con->ssl,bytes);
                if (err == SSL_ERROR_WANT_READ || err == SSL_ERROR_WANT_WRITE) {
                    usleep(1000);
                    continue;
                }else{
                    break;
                }

            }
        }  
    if((frame->payload!=NULL)&&frame->payload_capacity>0){
        int totalWritePayload=0;
        while(totalWritePayload<frame->payload_capacity){
            int bytes=SSL_write(con->ssl,frame->payload+totalWritePayload,frame->payload_capacity-totalWritePayload);
            if(bytes>0){
                totalWritePayload+=bytes;
            }else{
                int err=SSL_get_error(con->ssl,bytes);
                if (err == SSL_ERROR_WANT_READ || err == SSL_ERROR_WANT_WRITE) {
                    usleep(1000);
                    continue;
                }else{
                    break;
                }

            }
        }  
    }
}

void handlePingFrame(HTTP2Frame* frame, HTTP2Connection* con) {
    if (frame->flags & HTTP2_FLAG_ACK) {
        return;
    }
    printf("Got ping\n");
    HTTP2Frame pongFrame = {
        .length = 8,                          
        .type = HTTP2_FRAME_PING,
        .flags = HTTP2_FLAG_ACK,              
        .stream_id = 0,                       
        .payload = frame->payload,            
        .payload_capacity = 8
    };
    sendFrame(con, &pongFrame, 9);
}

void closeConnection(HTTP2Connection* con){
    SSL_shutdown(con->ssl);
    SSL_free(con->ssl);
    con->ssl=NULL;
    close(con->clientFd);
    con->clientFd=-1;
    free(con);
}
#ifndef HTTP2_FRAME_H
#define HTTP2_FRAME_H
#define HTTP2_FLAG_END_STREAM  0x01
#define HTTP2_FLAG_END_HEADERS 0x04
#define HTTP2_FLAG_ACK         0x01 

#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <arpa/inet.h>

typedef enum {
    HTTP2_FRAME_DATA          = 0x0,
    HTTP2_FRAME_HEADERS       = 0x1,
    HTTP2_FRAME_SETTINGS      = 0x4,
    HTTP2_FRAME_PING          = 0x6,
    HTTP2_FRAME_GOAWAY        = 0x7,
    HTTP2_FRAME_WINDOW_UPDATE = 0x8
} HTTP2FrameType;

typedef struct {
    uint32_t length;      
    uint8_t  type;
    uint8_t  flags;
    uint32_t stream_id;   
    uint8_t* payload;
    int payload_capacity; 
} HTTP2Frame;

HTTP2Frame* createFrame(uint8_t type, uint8_t flags, uint32_t stream_id, uint32_t length, const uint8_t* payload);
void freeFrame(HTTP2Frame* frame);
int serializeFrame(HTTP2Frame* frame, uint8_t* buffer);
HTTP2Frame* parseFrame(const uint8_t* buffer, int len);
HTTP2Frame* createSettingsFrame(const uint8_t* payload, uint32_t length);
HTTP2Frame* createHeadersFrame(uint32_t stream_id, const uint8_t* payload, uint32_t length, int end_stream);
HTTP2Frame* createDataFrame(uint32_t stream_id, const uint8_t* payload, uint32_t length, int end_stream);

#endif 
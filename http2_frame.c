#include"http2_frame.h"

HTTP2Frame* createFrame(uint8_t type, uint8_t flags, uint32_t stream_id, uint32_t length, const uint8_t* payload){
    HTTP2Frame* newFrame=(HTTP2Frame*)malloc(sizeof(HTTP2Frame));
    if(newFrame==NULL){
        return NULL;
    }
    newFrame->type=type;
    newFrame->flags=flags;
    newFrame->stream_id=(stream_id&0x7FFFFFFF);
    newFrame->length=length;
    if(newFrame->length>0&&payload){
        newFrame->payload_capacity=newFrame->length;
        newFrame->payload=(uint8_t*)malloc(sizeof(uint8_t)*(newFrame->length+1));
        if(newFrame->payload==NULL){
            free(newFrame);
            return NULL;
        }
        memcpy(newFrame->payload,payload,newFrame->length);
        newFrame->payload[newFrame->length]='\0';
    }else{
        newFrame->payload_capacity=newFrame->length;
        newFrame->payload=NULL;
    }
    return newFrame;
}

int serializeFrame(HTTP2Frame* frame, uint8_t* buffer){
    buffer[0]=(frame->length>>16)&0xFF;
    buffer[1]=(frame->length>>8)&0xFF;
    buffer[2]=frame->length & 0xFF;
    buffer[3]=frame->type;
    buffer[4]=frame->flags;
    uint32_t sid=htonl(frame->stream_id);
    memcpy(buffer+5,&sid,4);
    return 9;
}

HTTP2Frame* parseFrame(const uint8_t* buffer, int len){
    if(len<9){
        return NULL;
    }
    uint32_t len0=((buffer[0]<<16))|((buffer[1]<<8))|(buffer[2]);
    uint8_t type=buffer[3];
    uint8_t flags=buffer[4];
    uint32_t raw_id;
    memcpy(&raw_id, buffer + 5, 4);
    uint32_t id = ntohl(raw_id) & 0x7FFFFFFF;
    const uint8_t* payload = (len > 9) ? (buffer + 9) : NULL;
    return createFrame(type,flags,id,len0,payload);
}

HTTP2Frame* createSettingsFrame(const uint8_t* payload, uint32_t length){
    return createFrame(HTTP2_FRAME_SETTINGS, 0x00, 0, length, payload);
}

HTTP2Frame* createHeadersFrame(uint32_t stream_id, const uint8_t* payload, uint32_t length, int end_stream) {
    uint8_t flags = HTTP2_FLAG_END_HEADERS;
    if (end_stream) {
        flags |= HTTP2_FLAG_END_STREAM; 
    }
    return createFrame(HTTP2_FRAME_HEADERS, flags, stream_id, length, payload);
}

HTTP2Frame* createDataFrame(uint32_t stream_id, const uint8_t* payload, uint32_t length, int end_stream) {
    uint8_t flags = 0x00;
    if (end_stream) {
        flags |= HTTP2_FLAG_END_STREAM;
    }
    return createFrame(HTTP2_FRAME_DATA, flags, stream_id, length, payload);
}

void freeFrame(HTTP2Frame* frame){
    if(frame!=NULL){
        if(frame->payload!=NULL){
            free(frame->payload);
            frame->payload=NULL;
        }
        free(frame);
    }
}
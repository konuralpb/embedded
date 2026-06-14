#ifndef __RGB_H__
#define __RGB_H__

#include "stdint.h"

typedef struct {
    unsigned char   r;
    unsigned char   b;
    unsigned char   g;
} rgbLed_t;



void rgbInit(void);
void rgbSend(rgbLed_t* led, uint8_t brightness) ;


#endif /* __RGB_H__ */
#include "../hdlc.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static hdlc_rx_t h; static uint8_t line[70000];
static int run(const uint8_t *l, size_t n, int inv, const uint8_t *d, size_t dl, int *bad){
    int ok=0; *bad=0;
    for(size_t i=0;i<n*8;i++){ hdlc_evt_t e=hdlc_bit(&h,((l[i/8]>>(i&7))&1)^inv);
        if(e==HDLC_OK){ if(h.len==dl+2 && !memcmp(h.buf,d,dl)) ok++; else *bad+=100; }
        if(e==HDLC_BAD) (*bad)++; }
    return ok; }
int main(void){
    int bad; uint8_t d[8000];
    uint8_t x[]="123456789"; uint16_t c=0xFFFF; for(int i=0;i<9;i++)c=hdlc_crc(c,x[i]); assert((uint16_t)~c==0x906E);
    // appel initial, puis DKBOOT TO7/70 (63 octets, donnees MAME)
    uint8_t call[]={0x00,0xFF,0x01}; hdlc_reset(&h);
    size_t n=hdlc_encode(call,3,line,sizeof line); assert(run(line,n,0,call,3,&bad)==1&&!bad);
    uint8_t dk[63]={0,0,1,0,0,0,0,0,0,0,2,0,0x20,'B','A','S','I','C',' ','M','I','C','R','O','S','O','F','T',' ','1','.','0',4,0,0,0,0,0,0x60,0xFF,0x37,0x9B,0x37,0x9C};
    n=hdlc_encode(dk,63,line,sizeof line); assert(run(line,n,0,dk,63,&bad)==1&&!bad);
    // aleatoire, avec beaucoup de FF/7E, et bruit entre les trames
    for(int t=0;t<20000;t++){ size_t l=2+rand()%(t%100?300:7000);
        for(size_t i=0;i<l;i++)d[i]=(rand()%3)?rand():(rand()&1?0xFF:0x7E);
        n=hdlc_encode(d,l,line,sizeof line); if(!n)continue;
        if(t&1){for(int i=0;i<rand()%20;i++)hdlc_bit(&h,rand()&1); for(int i=0;i<8;i++)hdlc_bit(&h,1);}
        assert(run(line,n,0,d,l,&bad)==1&&!bad);
        line[2+rand()%l]^=1<<(rand()&7); hdlc_reset(&h);
        assert(run(line,n,0,d,l,&bad)==0); hdlc_reset(&h); }
    puts("HDLC OK"); }

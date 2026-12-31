#include <string.h>
#include "theodore/src/motoemulator.h"
void RewindTape(void){} void SetModeTO(bool b){(void)b;} 
void RunIoOpcode(int o){(void)o;}
void LoadMemoFromArray(const char*r,unsigned n){ memset(car,0,CARTRIDGE_MEM_SIZE); memcpy(car,r,n>CARTRIDGE_MEM_SIZE?CARTRIDGE_MEM_SIZE:n); for(int i=1;i<4;i++) memcpy(car+0x4000*i,car,0x4000); cartype=0; carflags=4; Initprog(); }
unsigned device_serialize_size(void){return 0;} void device_serialize(void*d){(void)d;} void device_unserialize(const void*d){(void)d;}

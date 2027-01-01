// TO7/70 virtuel : applique le protocole cote poste et verifie la memoire chargee
#include "../server.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
static uint8_t mem[65536], cur[64], txf[2048], reply[2048]; static size_t txn; static int rn=-1, lossy;
static int lead_tx; static uint8_t num, pend; static int launched=-1, waiting; static uint8_t P=1; static char lastfile[16]; static bool echo_ok; static int errcode=-1;
static int min_lead=9;
static uint8_t flash_[688*4096];
static int br(const struct lfs_config*c,lfs_block_t b,lfs_off_t o,void*d,lfs_size_t n){(void)c;memcpy(d,flash_+b*4096+o,n);return 0;}
static int bp(const struct lfs_config*c,lfs_block_t b,lfs_off_t o,const void*d,lfs_size_t n){(void)c;for(lfs_size_t i=0;i<n;i++)flash_[b*4096+o+i]&=((uint8_t*)d)[i];return 0;}
static int be(const struct lfs_config*c,lfs_block_t b){(void)c;memset(flash_+b*4096,0xFF,4096);return 0;}
static int bs(const struct lfs_config*c){(void)c;return 0;}
static const struct lfs_config LC={.read=br,.prog=bp,.erase=be,.sync=bs,.read_size=1,.prog_size=256,.block_size=4096,.block_count=0,.cache_size=512,.lookahead_size=128,.block_cycles=500};
void hal_heure(uint8_t h[7]){uint8_t t[7]={30,12,26,1,2,3,0};memcpy(h,t,7);}
static uint8_t crv[48];
static bool lost(void){ return lossy && rand()%100<lossy; }
static void rep(const uint8_t*d,int n){ if(lost()) return; memcpy(reply,d,n); rn=n; }
static void exec_ctr(int c){ if(c==2){ if(cur[9]==0x7E) launched=cur[10]<<8|cur[11]; else { assert(cur[9]==0x86&&cur[14]==0x39); mem[cur[12]<<8|cur[13]]=cur[10]; } } if(c==6){ errcode=cur[9]; memcpy(crv,cur+9,48);} }
static uint8_t clen; static uint32_t base_a; static uint8_t lastnum=0xFF;
void hal_send3(uint8_t dst,uint8_t c,uint32_t gap,int lead){ (void)gap;(void)lead; rn=-1; echo_ok=false; if(dst!=P||lost())return;
    if((c&0xF0)==0x90){ waiting=1; num=1; lastnum=0xFF; uint8_t r[3]={0,0xA1,P}; rep(r,3); return; }
    if(!waiting){ if((c&0xF0)==0xC0){uint8_t r[3]={0,0xE0,P};rep(r,3);} return; }
    if((c&0xF0)==0xC0){ waiting=0; uint8_t r[3]={0,0xE0,P}; rep(r,3); if(cur[0]&0x80) exec_ctr(cur[0]&0x7F); return; }
    if((c&0xF0)==0xB0){ uint8_t n=c&7; bool rpt=n==lastnum; assert(rpt||n==num); uint32_t nb=cur[2]<<8|cur[3],a=cur[5]<<8|cur[6]; if(rpt)a=base_a; base_a=a; static uint8_t t[1100]={0}; t[1]=n; t[2]=P; memcpy(t+3,mem+a,nb); a+=nb; cur[5]=a>>8;cur[6]=a; if(!rpt){lastnum=n;num=(n+1)&7;} rep(t,nb+3); return; }
    if((c&0xF0)==0xD0||(c&0xF0)==0x80){ pend=c; echo_ok=!lost(); return; } assert(0); }
void hal_prep(const uint8_t*d,size_t n,int lead){ lead_tx=lead; memcpy(txf,d,n); txn=n; }
void hal_fire(uint32_t g){ (void)g; if(lost()||lead_tx<min_lead)return; assert(txf[0]==P&&txf[2]==0); uint8_t n=txf[1]; if((pend&0xF0)==0x80) assert(n==(pend&7)); bool rpt=n==lastnum; assert(rpt||n==num);
    if((pend&0xF0)==0xD0){ unsigned L=(pend&15)*4; assert(L>=12&&L<=60); if(txn!=L+3) return; if(!rpt){ memcpy(cur,txf+3,L); base_a=cur[5]<<8|cur[6]; if(!(cur[0]&0x80)) exec_ctr(cur[0]); } }
    else { uint32_t nb=cur[2]<<8|cur[3]; assert(txn==nb+3); uint32_t a=cur[5]<<8|cur[6]; if(rpt)a=base_a; base_a=a; assert(a+nb<=65536); memcpy(mem+a,txf+3,nb); a+=nb; cur[5]=a>>8;cur[6]=a; }
    if(!rpt){ lastnum=n; num=(n+1)&7; } uint8_t r[3]={0,0xE0|((n+1)&7),P}; rep(r,3); }
void hal_echo_tx(uint32_t g,uint32_t l){ (void)g;(void)l; uint8_t r[70]={0,0,P}; memcpy(r+3,cur,clen); memcpy(reply,r,clen+3); rn=clen+3; }
bool hal_echo_rx(uint32_t t){ (void)t; return echo_ok; }
int hal_recv(uint8_t*b,size_t m,uint32_t t){ (void)t; if(rn<0)return -1; assert((size_t)rn<=m); memcpy(b,reply,rn); int n=rn; rn=-1; return n; }
static uint8_t date_t[7]={1,1,27,12,30,0,0}; static bool date_ok=true; bool hal_date(uint8_t h[7]){memcpy(h,date_t,7);return date_ok;}
void hal_ext_monte(void){} int hal_ext_formate(void){return 128;} uint32_t hal_ext_ko(void){return 0;}
void hal_wait(uint32_t u){(void)u;}
void hal_evt(uint8_t t,uint8_t p,uint32_t a,uint32_t b,const char*s){ (void)p;(void)b; if(t==S_LANCE) strcpy(lastfile,s); if(!lossy) printf("  evt %d a=%lu %s\n",t,(unsigned long)a,s); }
static int req(uint8_t cta,uint16_t nb,uint16_t adr,const uint8_t*x,int nx){ uint8_t c[60]={9,cta,nb>>8,nb,0,adr>>8,adr,2,1}; memcpy(c+9,x,nx); int n=(9+nx+3)&~3; if(n<12)n=12; memset(cur,0,64); memcpy(cur,c,n); clen=n; errcode=-1; waiting=0; s_appel(0xF0|n/4,P,0); return errcode; }
static void fichiers(void){ // ecrit puis relit, avec pertes ; un echec de liaison est admis, jamais une corruption
    int ok=0,ko=0; for(int k=0;k<300;k++){ uint8_t f[14]={2}; memcpy(f+1,"ESSAI   DAT",11); f[12]=1; f[13]=0xFF; int n=1+rand()%5000; for(int i=0;i<n;i++)mem[0x6000+i]=rand();
        uint8_t tout=0xFF; req(42,0,0,&tout,1); req(45,0,0,f,12); if(req(39,0,0,f,14)){ko++;continue;} uint8_t nl[4]={crv[1]}; int e=req(41,n,0x6000,nl,4); int e2=req(42,0,0,nl,1); if(e||e2){ko++;continue;}
        if(req(36,0,0,f,12)){ko++;continue;} assert((crv[4]<<16|crv[5]<<8|crv[6])==n&&crv[2]==1&&crv[3]==0xFF); nl[0]=crv[1]; memset(mem+0xA000,0,6000); e=req(40,6000,0xA000,nl,4); if(e<0){ko++;continue;}
        assert(e==149&&(crv[1]<<8|crv[2])==n&&!memcmp(mem+0x6000,mem+0xA000,n)); ok++; }
    printf("FICHIERS OK, avec %d%% de pertes : %d aller-retour, %d interrompus\n",lossy,ok,ko); assert(ok>(lossy?200:299)); }
static void call(const uint8_t*c,int n){ memset(cur,0,64); memcpy(cur,c,n); clen=n; launched=errcode=-1; lastfile[0]=0; s_appel(0xF0|n/4,P,0); }
static int check(const uint8_t*f){ return !memcmp(mem+(f[128+38+3]<<8|f[128+38+4]),f+128+44,f[128+39]<<8|f[128+40]); }
// Faux modules, au format des vrais : en-tete, enregistrement 1 (application), 2 (code), 3 (lancement)
static uint8_t T0[128+38+6+1600+6], T1[128+38+6+9000+6];
#define F0 T0
#define F1 T1
static void module(uint8_t*m,uint32_t t,const char*nom,uint16_t adr,uint16_t exec,uint8_t appl){ f_entete(m,NULL,2,0,2,appl,t-128); uint8_t*r=m+128; r[0]=1; r[2]=appl; r[3]=0x40; r+=38; uint32_t n=t-128-38-12;
    r[0]=2; r[1]=n>>8; r[2]=n; r[3]=adr>>8; r[4]=adr; for(uint32_t i=0;i<n;i++)r[6+i]=rand(); r+=6+n; r[0]=3; r[3]=exec>>8; r[4]=exec; lfs_file_t f; char c[30]; sprintf(c,"SYSTEME/%s",nom); assert(f_open1(&f,c,LFS_O_WRONLY|LFS_O_CREAT)>=0); assert(lfs_file_write(&fs,&f,m,t)==(int)t); assert(!lfs_file_close(&fs,&f)); }
int main(void){ memset(flash_,0xFF,sizeof flash_); f_init(&LC); module(T0,sizeof T0,"MENU.TO7",0x9000,0x9000,0); module(T1,sizeof T1,"BASIC.TO7",0xA000,0xA123,1); postes[1].ord=2; int sv=lossy; lossy=0; fichiers(); lossy=8; fichiers(); lossy=sv; memset(mem,0,65536);
    int ex1=0; { uint32_t q=128+38; q+=6+(F1[q+1]<<8|F1[q+2]); ex1=F1[q+3]<<8|F1[q+4]; } uint8_t dk[60]={0,0,0,0,0,0,0,2,0}; memcpy(dk+9," BASIC MICROSOFT 1.0\x04\0\0\0\0\0\x60\xFF\x37\x9B\x37\x9C",32);
    uint8_t ch[24]={9,55,0,0,0,0,0,2,0,1}; memcpy(ch+10,"BASIC   TO7",11);
    call(dk,60); assert(launched==0x9000&&check(F0)&&mem[0x5FF7]==0);
    call(ch,24); assert(launched==ex1&&check(F1)&&mem[0x5FF7]==1);
    memcpy(ch+10,"ABSENT  TO7",11); call(ch,24); assert(launched==0x9000);
    ch[21]=1; call(ch,24); assert(errcode==134&&launched==-1);
    uint8_t cl[12]={9,56,0,0,0,0,0,2}; call(cl,12); assert(errcode==0);
    dk[10]='X'; call(dk,60); assert(launched==-1&&postes[1].etat==P_LIBRE); dk[10]='B';
    int ok=0; lossy=8; memcpy(ch+10,"BASIC   TO7",11); ch[21]=0;
    for(int i=0;i<2000;i++){ memset(mem,0,65536); call(ch,24); if(launched==ex1){ assert(check(F1)); ok++; } }
    printf("SERVEUR OK, avec 8%% de pertes : %d/2000 chargements\n",ok); assert(ok>1800); }

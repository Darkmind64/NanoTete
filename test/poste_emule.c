// Serveur pour essayer le poste emule sans Pico : lit [numero][longueur sur 4 octets][consigne et donnees], repond [code][longueur][operations]
// gcc -w -DLFS_NO_DEBUG -DLFS_NO_ERROR -DLFS_NO_WARN -o pe test/poste_emule.c lfs/lfs.c lfs/lfs_util.c && ./pe DOSSIER_SYSTEME DOSSIER_RESEAU
#include <stdio.h>
#include <stdlib.h>
#include <dirent.h>
#include <time.h>
#include "../server.h"
void hal_send3(uint8_t a,uint8_t b,uint32_t c,int d){} void hal_prep(const uint8_t*a,size_t n,int l){} void hal_fire(uint32_t g){} void hal_echo_tx(uint32_t g,uint32_t l){}
void hal_ext_monte(void){} int hal_ext_formate(void){return 128;} uint32_t hal_ext_ko(void){return 0;}
bool hal_echo_rx(uint32_t t){return false;} int hal_recv(uint8_t*b,size_t m,uint32_t t){return -1;} void hal_wait(uint32_t u){}
void hal_evt(uint8_t t,uint8_t p,uint32_t a,uint32_t b,const char*x){ if(t>1&&t!=S_SERVI) fprintf(stderr,"  [%u] evt %u %lu %lu %s\n",p,t,(unsigned long)a,(unsigned long)b,x); }
void hal_heure(uint8_t h[7]){ time_t t=time(0); struct tm*x=localtime(&t); h[0]=x->tm_mday;h[1]=x->tm_mon+1;h[2]=x->tm_year%100;h[3]=x->tm_hour;h[4]=x->tm_min;h[5]=x->tm_sec;h[6]=0; }
bool hal_date(uint8_t h[7]){hal_heure(h);return true;}
static uint8_t F[688*4096], buf[65536];
static int br(const struct lfs_config*c,lfs_block_t b,lfs_off_t o,void*d,lfs_size_t n){memcpy(d,F+b*4096+o,n);return 0;}
static int bp(const struct lfs_config*c,lfs_block_t b,lfs_off_t o,const void*d,lfs_size_t n){for(lfs_size_t i=0;i<n;i++)F[b*4096+o+i]&=((uint8_t*)d)[i];return 0;}
static int be(const struct lfs_config*c,lfs_block_t b){memset(F+b*4096,0xFF,4096);return 0;}
static int bs(const struct lfs_config*c){return 0;}
static struct lfs_config N={.read=br,.prog=bp,.erase=be,.sync=bs,.read_size=1,.prog_size=256,.block_size=4096,.block_count=0,.cache_size=512,.lookahead_size=128,.block_cycles=500};
static travail_t j;
static int J(int op,int n,const char*a,const char*b,uint32_t len){ memset(&j,0,sizeof j); j.op=op; j.n=n; strcpy(j.a,a); strcpy(j.b,b); j.buf=buf; j.max=65536; j.len=len; j.fs=&N; return j_faire(&j); }
static void copie(const char*disque,const char*rep){ J(J_DISQUE,0,disque,"",0); DIR*q=opendir(rep); struct dirent*e; while((e=readdir(q))){ if(e->d_name[0]=='.')continue; char p[500]; sprintf(p,"%s/%s",rep,e->d_name); FILE*f=fopen(p,"rb"); int n=fread(buf,1,65536,f); fclose(f); int k=J(J_ECRIRE,0,disque,e->d_name,n); if(k) fprintf(stderr,"%s : %d\n",p,k); } closedir(q); }
int main(int c,char**v){ memset(F,0xFF,sizeof F); f_init(&N); copie("SYSTEME",v[1]); copie("RESEAU",v[2]); strcpy(f_mont[0],"SYSTEME"); strcpy(f_mont[1],"RESEAU");
  uint8_t h[5]; while(fread(h,1,5,stdin)==5){ uint32_t n=h[1]<<24|h[2]<<16|h[3]<<8|h[4]; if(n>sizeof buf||fread(buf,1,n,stdin)!=n) break;
    int e=J(J_POSTE,h[0],"","",n); uint32_t l=e?0:j.len; uint8_t r[5]={e,l>>24,l>>16,l>>8,l}; fwrite(r,1,5,stdout); fwrite(buf,1,l,stdout); fflush(stdout); }
  return 0; }

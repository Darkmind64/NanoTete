// TO7/70 virtuel (theodore) relie au vrai code du serveur
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#define _GNU_SOURCE
#include <time.h>
#include <fcntl.h>
#include "theodore/src/motoemulator.h"
#include "theodore/src/6809cpu.h"
#include "theodore/src/video.h"
extern void keyboard(int,bool);
#include "../server.h"
#include "../lfs/lfs.h"
extern unsigned char netrom[]; extern char *pagevideo;
static uint8_t flash[688*4096]; static const char *imgf;
static int bd_r(const struct lfs_config*c,lfs_block_t b,lfs_off_t o,void*d,lfs_size_t n){(void)c;memcpy(d,flash+b*4096+o,n);return 0;}
static int bd_p(const struct lfs_config*c,lfs_block_t b,lfs_off_t o,const void*d,lfs_size_t n){(void)c;for(lfs_size_t i=0;i<n;i++)flash[b*4096+o+i]&=((uint8_t*)d)[i];return 0;}
static int bd_e(const struct lfs_config*c,lfs_block_t b){(void)c;memset(flash+b*4096,0xFF,4096);return 0;}
static int bd_s(const struct lfs_config*c){(void)c;return 0;}
static const struct lfs_config LC={.read=bd_r,.prog=bd_p,.erase=bd_e,.sync=bd_s,.read_size=1,.prog_size=256,.block_size=4096,.block_count=0,.cache_size=512,.lookahead_size=128,.block_cycles=500};
// ---- cote poste ----
static uint8_t cur[64], tf[2048], rep_[2048]; static int tn, rn=-1; static uint8_t pend, clen; static bool att, echo_; static int lance=-1; static uint32_t tours; static uint8_t dk[60];
static int trace=1; static bool eok;
#define MR(a) ((uint8_t)Mgetc(a))
static void rcv(const uint8_t*d,int n){memcpy(rep_,d,n);rn=n;}
static void ramr(void){ // consigne courante en RAM reseau (page forme)
  char s=port[3]; Mputc(0xE7C3,s|1); for(int i=0;i<61;i++) Mputc(0x5F60+i,cur[i]); Mputc(0xE7C3,s); }
static void sous_prog0(uint16_t a);
static void sous_prog(uint16_t a){ char ra=*dc6809_a,rb=*dc6809_b,rd=*dc6809_dp,rc=dc6809_cc; short x=dc6809_x,y=dc6809_y,u=dc6809_u; dc6809_cc|=0x50; sous_prog0(a); *dc6809_a=ra;*dc6809_b=rb;*dc6809_dp=rd;dc6809_cc=rc;dc6809_x=x;dc6809_y=y;dc6809_u=u; }
static void sous_prog0(uint16_t a){ // execute a jusqu'au RTS
  uint16_t pc=dc6809_pc,s=dc6809_s; dc6809_s-=2; Mputw(dc6809_s,(short)0xE7B0); dc6809_pc=a; int g=0; while(dc6809_pc!=0xE7B0&&g++<2000000) Run(1); if(g>=2000000) printf("!! boucle a %04X\n",a); dc6809_pc=pc; dc6809_s=s; }
static void ctr(int c){
  if(c==2){ ramr(); if(cur[9]==0x7E){ lance=cur[10]<<8|cur[11]; } else if(cur[9]==0x1A&&cur[15]==0x7E){ lance=cur[16]<<8|cur[17]; dc6809_cc=0xFF; dc6809_s=cur[13]<<8|cur[14]; } else { {char p=port[3]; Mputc(0xE7C3,p|1); sous_prog(0x5F69); Mputc(0xE7C3,p);}} }
  if(c==6){ uint16_t a=0; char p=port[3]; Mputc(0xE7C3,p|1); a=Mgetw(0x5FF4); Mputc(0xE7C3,p); int n=MR(a); for(int i=0;i<n;i++) Mputc(a+1+i,cur[9+i]); if(trace>1) printf("  CR n=%d a=%04X : %02X %02X %02X %02X %02X %02X %02X\n",n,a,cur[9],cur[10],cur[11],cur[12],cur[13],cur[14],cur[15]); }
  if(c==3){ uint16_t a=cur[5]<<8|cur[6]; ramr(); for(;;){ int k=a>=0x5F60&&a<0x5F9C?cur[a-0x5F60]:MR(a); a++; if(k==4)break; *dc6809_b=k; sous_prog(0xE803);} }
  if(c>6){ uint16_t a; char p=port[3]; ramr(); Mputc(0xE7C3,p|1); a=Mgetw(0x5FFA); printf("  code tache %d -> %04X\n",c,a); dc6809_s-=2; Mputw(dc6809_s,dc6809_pc); dc6809_pc=a; *dc6809_a=c; dc6809_u=0x5F5F; } }
void hal_send3(uint8_t d,uint8_t c,uint32_t g,int l){(void)g;(void)l;rn=-1;echo_=false; uint8_t k=c&0xF0,r[3]={0,0,d};
  if(d!=1) return;
  if(k==0xF0){ if(!eok) return; echo_=true; pend=c; return; }
  if(k==0x90){att=true; r[1]=0xA1; rcv(r,3);} else if(k==0xA0){ att=true; r[1]=0xC0; rcv(r,3);} else if(k==0xE0) ;
  else if(k==0xC0){ r[1]=0xE0; rcv(r,3); if(att){att=false; if(cur[0]&0x80) ctr(cur[0]&0x7F);} }
  else if(k==0xB0){ uint16_t a=cur[5]<<8|cur[6],n=cur[2]<<8|cur[3]; static uint8_t t[1100]; t[0]=0;t[1]=c&7;t[2]=1; char s=port[3]; if(cur[4]) Mputc(0xE7C3,cur[4]==1?s|1:s&~1); for(int i=0;i<n;i++)t[3+i]=MR(a+i+(cur[4]?0x4000:0)); Mputc(0xE7C3,s); a+=n; cur[5]=a>>8;cur[6]=a; rcv(t,n+3);}
  else {pend=c; echo_=true;} }
void hal_prep(const uint8_t*d,size_t n,int l){(void)l;memcpy(tf,d,n);tn=n;}
void hal_fire(uint32_t g){(void)g; uint8_t r[3]={0,0,1};
  if((pend&0xF0)==0xF0){ if(tn!=(pend&15)*4+3)abort(); memcpy(cur,tf+3,tn-3); r[1]=0x90; rcv(r,3); return; }
  if((pend&0xF0)==0xD0){ memset(cur,0,64); memcpy(cur,tf+3,tn-3); if(tn!=(pend&15)*4+3)abort(); if(!(cur[0]&0x80)) ctr(cur[0]); }
  else { uint16_t a=cur[5]<<8|cur[6]; int n=cur[2]<<8|cur[3]; if(tn!=n+3)abort(); char s=port[3]; if(a>=0x4000&&a<0x6000&&trace>1) printf("  ecran page %d %04X\n",cur[4],a); if(cur[4]) Mputc(0xE7C3,cur[4]==1?s|1:s&~1); for(int i=0;i<n;i++) Mputc(a+i,tf[3+i]); Mputc(0xE7C3,s); a+=n; cur[5]=a>>8;cur[6]=a; }
  r[1]=0xE0|((tf[1]+1)&7); rcv(r,3); }
void hal_echo_tx(uint32_t g,uint32_t l){(void)g;(void)l; uint8_t r[70]={0,0,1}; memcpy(r+3,cur,clen); memcpy(rep_,r,clen+3); rn=clen+3;}
bool hal_echo_rx(uint32_t t){(void)t;return echo_;}
int hal_recv(uint8_t*b,size_t m,uint32_t t){(void)m;(void)t;if(rn<0)return -1;memcpy(b,rep_,rn);int n=rn;rn=-1;return n;}
static void pas(long); static bool dansw; void hal_wait(uint32_t u){ if(u>=10000&&!att&&!dansw){ dansw=1; int l=lance; pas(u); lance=l; dansw=0; } }
void hal_heure(uint8_t h[7]){ time_t t=1798675200; struct tm*x=gmtime(&t); h[0]=x->tm_mday;h[1]=x->tm_mon+1;h[2]=x->tm_year%100;h[3]=x->tm_hour;h[4]=x->tm_min;h[5]=x->tm_sec;h[6]=0; }
static const char*EV[]={"appel","init","demande","charge","charge ok","LANCE","libere","reprise","ECHEC","refus","inconnu","message","listing","diffuse","ecran","servi"};
void note(int,int,uint32_t,uint32_t,const char*);
void hal_evt(uint8_t t,uint8_t p,uint32_t a,uint32_t b,const char*s){ note(t,p,a,b,s); if(trace&&t!=S_APPEL) printf("  [%u] %s %lu %lu %s\n",p,EV[t],(unsigned long)a,(unsigned long)b,s); }
static void appel(const uint8_t*c,int n){ memset(cur,0,64); memcpy(cur,c,n); cur[7]=2; { char p=port[3]; Mputc(0xE7C3,p|1); cur[8]=MR(0x5FF7); Mputc(0xE7C3,p);} if(trace>1){printf("  > ");for(int i=0;i<n;i++)printf("%02X ",cur[i]);puts("");} clen=n; s_appel(0xF0|n/4,1,0); ramr(); }
static void rts(void){ dc6809_pc=Mgetw(dc6809_s); dc6809_s+=2; }
// ---- marche ----
static char keys[4096]; static int kr,kw; static double cyct, kt;
#define KOK (kr<kw&&cyct>=kt)
static char sortie[200000]; static int ns;
static void pas(long cyc){ long av=cyc; while(cyc>0){ cyct+=av-cyc; av=cyc; uint16_t pc=dc6809_pc;
  { static uint16_t h[256]; static int hi,fait; h[hi++&255]=pc; if(trace==9&&pc>=0x7790&&pc<0x77BC) printf("S%04X@%04X ",(uint16_t)dc6809_s,pc); if(!fait&&pc>=0x4000&&pc<0x5F00){ fait=1; printf("!! plante :"); for(int q=140;q>0;q--) printf(" %04X",h[(hi-q)&255]); printf(" s=%04X u=%04X x=%04X y=%04X\n",(uint16_t)dc6809_s,(uint16_t)dc6809_u,(uint16_t)dc6809_x,(uint16_t)dc6809_y);} }
  if(pc==0xE803&&ns<199990){ int k=(uint8_t)*dc6809_b; if(k==13||(k>=32&&k<127)) sortie[ns++]=k==13?'\n':k; }
  if(pc==0xE806&&KOK){ if(keys[kr]==13||keys[kr]==1) kt=cyct+1.2e6; if(keys[kr]==1){kr++;continue;}  *dc6809_b=keys[kr++]; dc6809_cc&=~4; if(!*dc6809_b) dc6809_cc|=4; rts(); continue; }
  if(0&&pc==0xE806){ *dc6809_b=0; dc6809_cc|=4; cyc-=300; rts(); continue; }
  if(pc==0xE809&&KOK){ if(KOK) dc6809_cc|=1; else dc6809_cc&=~1; cyc-=100; rts(); continue; }
  if(pc>=0xE000&&pc<0xE7B0){
    if(pc==0xE007){ uint8_t c[60]={0}; for(int i=0;i<32;i++)c[9+i]=MR(i); Mputc(0x6052,1); lance=-1; appel(c,60); rts(); if(lance>=0){dc6809_pc=lance;lance=-1;} else printf("  DKBOOT rend la main\n"); continue; }
    if(pc==0xE025){ uint16_t x=dc6809_x; int n=MR(x); uint8_t c[64]={0}; if(MR(x+1)) printf("  appel vers poste %d !\n",MR(x+1)); for(int i=0;i<n-1+1&&i<60;i++)c[i]=MR(x+2+i); lance=-1; appel(c,((n-1)+3)&~3); rts(); if(lance>=0){dc6809_pc=lance;lance=-1;} dc6809_cc&=~1; continue; }
    if(pc==0xE041){ netrom[0x7B1]=0x3B; dc6809_pc=0xE7B1; Run(1); continue; }
    if(pc!=0xE028&&pc!=0xE02B) printf("  !! ROM reseau %04X\n",pc);
    rts(); continue; }
  Run(1); cyc-=4; } }
static void ppm(const char*n){ FILE*f=fopen(n,"wb"); fwrite(ram,1,8000,f); fwrite(ram+8192,1,8000,f); fclose(f); }
static void tape(const char*s){ for(;*s;s++) keys[kw++]=*s=='|'?13:*s=='~'?1:*s; }
static void installe(const char*disque,const char*path){ char ch[80]; const char*b=strrchr(path,'/'); b=b?b+1:path; FILE*f=fopen(path,"rb"); static uint8_t d[200000]; int n=fread(d,1,sizeof d,f); fclose(f); lfs_mkdir(&fs,disque); sprintf(ch,"%s/%s",disque,b); lfs_file_t g; f_open1(&g,ch,LFS_O_WRONLY|LFS_O_CREAT|LFS_O_TRUNC); lfs_file_write(&fs,&g,d,n); if(lfs_file_close(&fs,&g)<0) printf("!! plein %s\n",ch); }
static uint8_t big[70000]; int tete=1;
#include <sys/socket.h>
#include <sys/time.h>
#include <netinet/in.h>
#include <unistd.h>
static double t_ms(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec*1e3+t.tv_nsec/1e6;} static double T0;
static struct{uint32_t t,a,b;uint8_t y,p;char x[36];}sv[1000];static int nsv;
static void argu(char*h,const char*n,char*o){*o=0;char*f=strstr(h," HTTP/"),*p=strchr(h,'?');int l=strlen(n),k=0;for(;p&&p<f;p=strchr(p+1,'&')){if(strncmp(p+1,n,l)||p[1+l]!='=')continue;for(p+=l+2;p<f&&*p!='&'&&k<39;p++){unsigned x;if(*p=='%'&&sscanf(p+1,"%2x",&x)==1){o[k++]=x;p+=2;}else o[k++]=*p;}o[k]=0;return;}}
void hal_ext_monte(void){} int hal_ext_formate(void){return 128;} uint32_t hal_ext_ko(void){return 0;}
bool hal_date(uint8_t h[7]){ hal_heure(h); return true; }
static void rep_http(int c,const char*st,const char*ty,const char*x,const void*d,int n){char h[300];int l=sprintf(h,"HTTP/1.1 %s\r\nContent-Type: %s\r\nContent-Length: %d\r\n%sConnection: close\r\n\r\n",st,ty,n,x);write(c,h,l);while(n>0){int k=write(c,d,n);if(k<=0)break;d=(char*)d+k;n-=k;}}
static void http(int c){ static char h[80000]; int n=0,k; char*e=0; while(!e&&(k=read(c,h+n,sizeof h-n-1))>0){n+=k;h[n]=0;e=strstr(h,"\r\n\r\n");} if(!e)return; e+=4; char*cl=strcasestr(h,"content-length:"); int L=cl?atoi(cl+15):0; while(h+n-e<L&&(k=read(c,h+n,sizeof h-n-1))>0){n+=k;}
  char m[60]={0}; sscanf(h,"%*s %50[^? ]",m); char d[40],f[40],nn[40],p[40]; argu(h,"d",d);argu(h,"f",f);argu(h,"n",nn);argu(h,"p",p); bool post=h[0]=='P'; static uint8_t b[150000]; travail_t j={0}; j.buf=b;j.max=65536;j.n=atoi(p);strcpy(j.a,d);strcpy(j.b,f);argu(h,"o",p); j.pos=atoi(p); j.fs=&LC;  int op=-1; const char*ty="application/octet-stream";
  if(!strcmp(m,"/")){ FILE*g=fopen("../page.html","rb"); int z=fread(b,1,150000,g); fclose(g); rep_http(c,"200 OK","text/html; charset=utf-8","",b,z); return; }
  if(!strcmp(m,"/etat")){ int z=sprintf(b,"{\"version\":\"2.9\",\"rssi\":-50,\"tete\":%s,\"disques\":true,\"heure\":\"30/12/26 14:05:12\",\"heure_sure\":true}",tete?"true":"false"); rep_http(c,"200 OK","application/json","",b,z); return; }
  if(!strcmp(m,"/log")){ rep_http(c,"200 OK","text/plain","X-Suite: 5\r\n","trames\n",7); return; }
  if(!strcmp(m,"/tableau")&&!post){ int z=sprintf(b,"["); for(int i=0;i<32;i++){ if(i&&f_com[i][0]==0xFF)continue; char t[31]={0}; memcpy(t,f_com[i]+2,30); for(int q=0;q<30;q++)if(t[q]<32)t[q]=0; z+=sprintf(b+z,"%s[%d,\"%s\"]",z>1?",":"",i,t);} z+=sprintf(b+z,"]"); rep_http(c,"200 OK","application/json","",b,z); return; }
  if(!strcmp(m,"/suivi")){ int q=atoi(nn),z; poste_t P=*(poste_t*)&postes[1]; z=sprintf(b,"{\"ms\":%d,\"postes\":[",(int)(t_ms()-T0)); if(P.etat)z+=sprintf(b+z,"{\"n\":1,\"etat\":%d,\"ord\":%d,\"fichier\":\"%s\",\"fait\":%d,\"total\":%d,\"appels\":%d,\"reprises\":0,\"vu\":0}",P.etat,P.ord,P.fichier,P.fait,P.total,P.appels); z+=sprintf(b+z,"],\"evts\":["); bool v=0; for(;q<nsv;q++,v=1)z+=sprintf(b+z,"%s[%u,%u,%u,%u,%u,\"%s\"]",v?",":"",sv[q].t,sv[q].p,sv[q].y,sv[q].a,sv[q].b,sv[q].x); z+=sprintf(b+z,"],\"n\":%d}",nsv); rep_http(c,"200 OK","application/json","",b,z); return; }
  if(post&&!strcasestr(h,"x-nanotete:")){ rep_http(c,"403 Refuse","text/plain","","non",3); return; }
  if(!post){ if(!strcmp(m,"/disques")){op=J_LISTE;ty="application/json";} if(!strcmp(m,"/impressions")){op=J_IMP_LISTE;ty="application/json";} if(!strcmp(m,"/fichier"))op=J_LIRE; if(!strcmp(m,"/impression")){op=J_IMP_LIRE;strcpy(j.a,f);} }
  else { memcpy(b,e,L); b[L]=0; j.len=L; if(!strcmp(m,"/fichier"))op=J_ECRIRE; if(!strcmp(m,"/suppr"))op=J_SUPPR; if(!strcmp(m,"/renomme")){op=J_RENOMME;strcpy(b,nn);} if(!strcmp(m,"/disque"))op=J_DISQUE; if(!strcmp(m,"/ote"))op=J_OTE_DISQUE; if(!strcmp(m,"/monte")){op=J_MONTE;argu(h,"l",p);j.n=atoi(p)-1;} if(!strcmp(m,"/suppr_imp")){op=J_IMP_SUPPR;strcpy(j.a,f);} if(!strcmp(m,"/tableau"))op=J_TABLEAU; if(!strcmp(m,"/message"))op=J_MESSAGE; if(!strcmp(m,"/programme"))op=J_PROGRAMME; if(!strcmp(m,"/module"))op=J_MODULE; if(!strcmp(m,"/ecran"))op=J_ECRAN; if(!strcmp(m,"/stop"))op=J_STOP; if(!strcmp(m,"/formate"))op=J_FORMATE; if(!strcmp(m,"/mode")){op=J_MODE;argu(h,"t",p);j.n=atoi(p);} if(!strcmp(m,"/protege")){op=J_PROTEGE;argu(h,"l",p);j.n=atoi(p);} if(!strcmp(m,"/imprime")){op=J_IMPRIME;argu(h,"x",p);b[0]=atoi(p);argu(h,"i",p);b[1]=atoi(p);argu(h,"m",p);j.n=atoi(p);} if(!strcmp(m,"/cmd")){argu(h,"c",p); extern int tete; tete=p[0]!='0'; rep_http(c,"200 OK","text/plain","","ok",2); return;} if(!strcmp(m,"/tele")){op=J_TELE;argu(h,"m",j.a);argu(h,"c",j.b);} }
  if(op<0){ rep_http(c,"404 Inconnu","text/plain","","?",1); return; }
  j.op=op; eok=true; if(op!=J_ECRIRE&&op!=J_TELE)j.len=0; lance=-1; int r=j_faire(&j); if(lance>=0){dc6809_pc=lance;lance=-1;} if(r||(post&&op!=J_ECRAN&&op!=J_TELE)){ char t[9]; sprintf(t,"%d",r); rep_http(c,r?"409 Refus":"200 OK","text/plain","",t,strlen(t)); } else rep_http(c,"200 OK",ty,"",b,j.len); }
void note(int t,int p,uint32_t a,uint32_t b,const char*x){ if(nsv<1000){ sv[nsv].t=t_ms()-T0; sv[nsv].y=t; sv[nsv].p=p; sv[nsv].a=a; sv[nsv].b=b; snprintf(sv[nsv].x,36,"%s",x); nsv++; } }
static void serveur(int port,int duree){ int s=socket(AF_INET,SOCK_STREAM,0),un=1; setsockopt(s,SOL_SOCKET,SO_REUSEADDR,&un,4); struct sockaddr_in a={AF_INET,htons(port)}; a.sin_addr.s_addr=htonl(INADDR_LOOPBACK); bind(s,(void*)&a,sizeof a); listen(s,20); fcntl(s,4,2048); double fin=t_ms()+duree*1e3; while(t_ms()<fin){ double d=t_ms(); pas(20000); int c; while((c=accept(s,0,0))>=0){ struct timeval tv={1,0}; setsockopt(c,SOL_SOCKET,SO_RCVTIMEO,&tv,sizeof tv); http(c); shutdown(c,1); close(c);} double r=20-(t_ms()-d); if(r>0)usleep(r*1000); } }
int main(int ac,char**av){ // commandes : i disque fichier | m lecteur disque | k texte | r secondes | e fichier | w p texte | q ...
  static pixel_fmt_t vb[800*400*2]; 
  T0=t_ms(); memset(flash,0xFF,sizeof flash); f_init(&LC); memset(netrom,0x39,0x7c0); memcpy(netrom,"REC\x2f",4);
  SetThomsonModel(TO7_70); SetLibRetroVideoBuffer(vb); setvbuf(stdout,0,_IONBF,0);
  for(int i=1;i<ac;i++){ char o=av[i][0]; travail_t j={0}; j.buf=big; j.max=65536;
    if(o=='i'){installe(av[i+1],av[i+2]);i+=2;} else if(o=='m'){ strcpy(f_mont[atoi(av[i+1])-1],av[i+2]); i+=2; }
    else if(o=='k'){tape(av[++i]);} else if(o=='r'){pas((long)(atof(av[++i])*1e6));} else if(o=='e'){ppm(av[++i]);} else if(o=='K'){ int k=strtol(av[++i],0,0); keyboard(k,1); pas(200000); keyboard(k,0); pas(200000);} else if(o=='p'){ printf("pc=%04X s=%04X u=%04X x=%04X dp=%02X cc=%02X touches restantes %d\n",dc6809_pc,(uint16_t)dc6809_s,(uint16_t)dc6809_u,(uint16_t)dc6809_x,(uint8_t)*dc6809_dp,(uint8_t)dc6809_cc,kw-kr); for(int q=0;q<atoi(av[i+1]);q++){printf("%04X ",dc6809_pc);pas(1);} i++; puts(""); } else if(o=='c'){ sortie[ns]=0; printf("@@%s\n",sortie); ns=0;} else if(o=='S'){ serveur(atoi(av[i+1]),atoi(av[i+2])); i+=2; } else if(o=='t'){trace=atoi(av[++i]);}
    else if(o=='M'){ j.op=J_MESSAGE;j.n=1;strcpy((char*)big,av[++i]); eok=true; printf("message %d\n",j_faire(&j)); }
    else if(o=='P'){ j.op=J_PROGRAMME;j.n=1;strcpy(j.a,av[i+1]);strcpy(j.b,av[i+2]);i+=2; eok=true; printf("diffusion %d\n",j_faire(&j)); }
    else if(o=='B'){ j.op=J_MODULE;j.n=1;strcpy(j.a,av[i+1]);strcpy(j.b,av[i+2]);i+=2; eok=true; lance=-1; printf("module %d\n",j_faire(&j)); if(lance>=0){dc6809_pc=lance;lance=-1;} }
    else if(o=='X'){ uint32_t a,n=0; char h[200]; strcpy(h,av[++i]); for(char*q=strtok(h," ,");q;q=strtok(0," ,")) big[n++]=strtoul(q,0,16); j.op=J_SCRIPT;j.n=1;j.len=n; eok=true; printf("script %d :",j_faire(&j)); for(a=0;a<j.len&&a<40;a++)printf(" %02X",big[a]); puts(""); }
    else if(o=='Z'){ j.op=J_STOP;j.n=1; eok=true; printf("stop %d\n",j_faire(&j)); }
    else if(o=='Y'){ char*x=av[++i]; j.op=J_TELE;j.n=1; strcpy(j.a,"33554431"); strcpy(j.b,"1"); j.len=strlen(x); for(int q=0;q<j.len;q++)big[q]=x[q]=='|'?13:x[q]; eok=true; int r=j_faire(&j); printf("tele %d pris %d curseur %d len %u\n",r,big[0],big[1],(unsigned)j.len); }
    else if(o=='E'){ j.op=J_ECRAN;j.n=1; eok=true; printf("ecran %d\n",j_faire(&j)); FILE*f=fopen(av[++i],"wb"); fwrite(big+8000,1,8000,f); fwrite(big,1,8000,f); fclose(f);}
    else if(o=='L'){ j.op=J_LISTE; printf("liste %d ",j_faire(&j)); big[j.len]=0; puts((char*)big);} 
    else if(o=='I'){ j.op=J_IMP_LISTE; j_faire(&j); puts((char*)big); }
    else if(o=='O'){ j.op=J_IMP_LIRE; strcpy(j.a,av[++i]); printf("imp %d [",j_faire(&j)); fwrite(big+16,1,j.len-16,stdout); puts("]"); }
    else if(o=='G'){ j.op=J_LIRE; strcpy(j.a,av[i+1]);strcpy(j.b,av[i+2]); int e=j_faire(&j); FILE*f=fopen(av[i+3],"wb"); fwrite(big,1,j.len,f); fclose(f); printf("lu %d %u\n",e,(unsigned)j.len); i+=3; }
    else if(o=='T'){ j.op=J_TABLEAU; strcpy((char*)big,av[++i]); j_faire(&j);} }
  return 0; }

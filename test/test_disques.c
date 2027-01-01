// Agrandissement des disques d'une version 2.6 (496 blocs) vers 688, coupures de courant, disque plein, gros fichiers.
// gcc -g -fsanitize=address,undefined -w -DLFS_NO_DEBUG -DLFS_NO_ERROR -DLFS_NO_WARN -DLFS_NO_ASSERT -o td test/test_disques.c lfs/lfs.c lfs/lfs_util.c && ./td ../disques
#include <stdio.h>
#include <stdlib.h>
#include <setjmp.h>
#include <dirent.h>
#include "../server.h"
void hal_send3(uint8_t a,uint8_t b,uint32_t c,int d){} void hal_prep(const uint8_t*a,size_t n,int l){} void hal_fire(uint32_t g){} void hal_echo_tx(uint32_t g,uint32_t l){}
void hal_ext_monte(void){} int hal_ext_formate(void){return 128;} uint32_t hal_ext_ko(void){return 0;}
bool hal_echo_rx(uint32_t t){return false;} int hal_recv(uint8_t*b,size_t m,uint32_t t){return -1;} void hal_wait(uint32_t u){} void hal_evt(uint8_t t,uint8_t p,uint32_t a,uint32_t b,const char*x){} void hal_heure(uint8_t h[7]){memset(h,1,7);}
static uint8_t date_t[7]={1,1,27,12,30,0,0}; static bool date_ok=true; bool hal_date(uint8_t h[7]){memcpy(h,date_t,7);return date_ok;}
#define VERIF(x) do{ if(!(x)){ printf("ECHEC ligne %d : %s\n",__LINE__,#x); exit(1);} }while(0)
static uint8_t F[4<<20], G[4<<20], buf[65536]; static long coupe=-1; static jmp_buf jb; static int ancien;
#define FS_OFF(b) ((b) < 496 ? 0x200000u + (b) * 4096 : 0x140000u + ((b) - 496) * 4096)
static void op(uint32_t o){ VERIF(o>=(ancien?0x200000u:0x140000u)&&o<0x3F0000u); if(coupe>=0&&coupe--==0) longjmp(jb,1); }
static int br(const struct lfs_config*c,lfs_block_t b,lfs_off_t o,void*d,lfs_size_t n){VERIF(b<688);memcpy(d,F+FS_OFF(b)+o,n);return 0;}
static int bp(const struct lfs_config*c,lfs_block_t b,lfs_off_t o,const void*d,lfs_size_t n){op(FS_OFF(b));for(lfs_size_t i=0;i<n;i++){uint8_t*p=F+FS_OFF(b)+o+i;*p&=((uint8_t*)d)[i];}return 0;}
static int be(const struct lfs_config*c,lfs_block_t b){op(FS_OFF(b));memset(F+FS_OFF(b),0xFF,4096);return 0;}
static int bs(const struct lfs_config*c){return 0;}
static struct lfs_config V={.read=br,.prog=bp,.erase=be,.sync=bs,.read_size=1,.prog_size=256,.block_size=4096,.block_count=496,.cache_size=512,.lookahead_size=64,.block_cycles=500};
static struct lfs_config N={.read=br,.prog=bp,.erase=be,.sync=bs,.read_size=1,.prog_size=256,.block_size=4096,.block_count=0,.cache_size=512,.lookahead_size=128,.block_cycles=500};
static const char*rac; static int nf;
static int J(int o,const char*a,const char*b,uint32_t len,uint32_t pos){ travail_t j={0}; j.op=o; strcpy(j.a,a); strcpy(j.b,b); j.buf=buf; j.max=65536; j.len=len; j.pos=pos; j.fs=&N; int e=j_faire(&j); travail_t*k=&j; static uint32_t l; l=k->len; extern uint32_t L; L=l; return e; } uint32_t L;
static void parcours(bool ecrit){ nf=0; DIR*r=opendir(rac); struct dirent*d; while((d=readdir(r))){ if(d->d_name[0]=='.')continue; char p[400]; sprintf(p,"%s/%s",rac,d->d_name); if(ecrit)J(J_DISQUE,d->d_name,"",0,0); DIR*q=opendir(p); struct dirent*e; while((e=readdir(q))){ if(e->d_name[0]=='.')continue; char g[700]; sprintf(g,"%s/%s",p,e->d_name); FILE*f=fopen(g,"rb"); static uint8_t t[65536]; uint32_t n=fread(t,1,65536,f); fclose(f);
  if(ecrit){memcpy(buf,t,n); VERIF(!J(J_ECRIRE,d->d_name,e->d_name,n,0));} else {VERIF(!J(J_LIRE,d->d_name,e->d_name,0,0)); VERIF(L==n&&!memcmp(buf,t,n));} nf++; } closedir(q);} closedir(r); }
int main(int c,char**v){ rac=v[1]; memset(F,0xFF,sizeof F); for(int i=0x100000;i<0x182000;i++)F[i]=rand();   // reste d'une mise a jour
  ancien=1; VERIF(!lfs_format(&fs,&V)&&!lfs_mount(&fs,&V)); fs_ok=true; parcours(true); VERIF(!lfs_unmount(&fs)); ancien=0; memcpy(G,F,sizeof F);
  int k; for(k=0;;k++){ memcpy(F,G,sizeof F); coupe=k; bool fini=!setjmp(jb); if(fini)f_init(&N); coupe=-1; f_init(&N); VERIF(fs_ok&&fs.block_count==688); parcours(false); if(fini)break; }
  printf("agrandissement OK : %d fichiers intacts, %d coupures de courant, %lu Ko libres sur %u\n",nf,k,(unsigned long)f_libre_ko(&fs),688*4);
  // gros fichier par morceaux
  J(J_DISQUE,"MATHS","",0,0);
  static uint8_t big[200000]; for(int i=0;i<200000;i++)big[i]=rand(); for(uint32_t o=0;o<200000;o+=49152){uint32_t n=F_MIN(49152,200000-o); memcpy(buf,big+o,n); VERIF(!J(J_ECRIRE,"MATHS","GROS.DAT",n,o));}
  uint32_t o=0; do{ VERIF(!J(J_LIRE,"MATHS","GROS.DAT",0,o)); VERIF(!memcmp(buf,big+o,L)); o+=L; }while(L==65536); VERIF(o==200000); VERIF(J(J_ECRIRE,"MATHS","GROS.DAT",10,5)==E_PARAM);
  // disque plein : remplacer un fichier ne doit pas perdre l'ancien
  memset(buf,'A',300); VERIF(!J(J_ECRIRE,"MATHS","GARDE.TXT",300,0)); int n=0,e; char nm[13]; for(;;){sprintf(nm,"R%d.DAT",n); memset(buf,n,60000); if((e=J(J_ECRIRE,"MATHS",nm,60000,0)))break; n++;} VERIF(e==E_PLEIN); VERIF(J(J_LIRE,"MATHS",nm,0,0)==E_ABSENT);
  memset(buf,'B',60000); VERIF(J(J_ECRIRE,"MATHS","GARDE.TXT",60000,0)==E_PLEIN); VERIF(!J(J_LIRE,"MATHS","GARDE.TXT",0,0)&&L==300&&buf[0]=='A'&&buf[299]=='A');
  lfs_unmount(&fs); f_init(&N); parcours(false); printf("disque plein OK apres %d fichiers de 60 Ko : anciens fichiers intacts\n",n);
  for(int i=0;i<n;i++){sprintf(nm,"R%d.DAT",i);VERIF(!J(J_SUPPR,"MATHS",nm,0,0));}
  // listing supprime pendant qu'il s'imprime
  uint8_t at[4]={1,0,0,0}; VERIF(!i_ajoute(3,at,0,"abc",3)); char im[20]; strcpy(im,i_chemin(i_ouvert[3],3)+5); VERIF(!J(J_IMP_SUPPR,im,"",0,0)); VERIF(!i_ajoute(3,at,0,"def",3)&&!i_clore(3)); printf("listing supprime en cours OK\n");
  // superbloc abime : rien n'est efface tout seul
  memcpy(G,F,sizeof F); for(int b=0;b<2;b++)for(int i=20;i<4096;i++)F[0x200000+b*4096+i]=0; memcpy(G,F,sizeof F); lfs_unmount(&fs); fs_ok=false; f_init(&N); VERIF(!fs_ok&&!memcmp(F,G,sizeof F)); VERIF(!J(J_FORMATE,"","",0,0)&&fs_ok&&fs.block_count==688); f_init(&N); VERIF(fs_ok); printf("disques illisibles : non effaces, reformatage sur demande OK\n");
  memset(F,0,sizeof F); fs_ok=false; f_init(&N); VERIF(fs_ok&&fs.block_count==688); printf("Pico neuf OK, %lu Ko libres\n",(unsigned long)f_libre_ko(&fs)); return 0; }

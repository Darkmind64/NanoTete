// gcc -g -fsanitize=address,undefined -o tg test/test_gardien.c && ./tg     (essais, retours en arriere et coupures de courant)
#include <stdio.h>
#include <stdlib.h>
#include <setjmp.h>
#include "../gardien/gardien.h"
#define V(x) do{ if(!(x)){ printf("ECHEC ligne %d : %s\n",__LINE__,#x); exit(1);} }while(0)
static uint8_t F[4<<20], G[4<<20]; static int coupe=-1; static jmp_buf jb;
static const uint8_t *g_lit(uint32_t o){ return F+o; }
static void g_efface(uint32_t o){ if(coupe>=0&&coupe--==0){ for(int i=0;i<4096;i++) if(rand()&1) F[o+i]|=rand(); longjmp(jb,1);} memset(F+o,0xFF,4096); }
static void g_prog(uint32_t o,const uint8_t*p){ int n=256; bool c=coupe>=0&&coupe--==0; if(c)n=rand()%256; for(int i=0;i<n;i++)F[o+i]&=p[i]; if(c)longjmp(jb,1); }
static uint32_t ecrit(int k,int graine,uint32_t len){ srand(graine); for(uint32_t i=0;i<len;i++)F[G_OFF[k]+i]=rand(); uint32_t v[2]={0x20080000,0x10000101}; memcpy(F+G_OFF[k],v,8); return g_crc(F+G_OFF[k],len,0); }
int main(void){ memset(F,0xFF,sizeof F); V(g_crc((const uint8_t*)"123456789",9,0)==0xCBF43926); V(g_choisit()==-1);
  ecrit(0,1,5000); V(g_choisit()==0); uint32_t c=ecrit(1,2,5000);
  g_propose(1,5000,c); for(int i=0;i<3;i++)V(g_choisit()==1); V(g_choisit()==0); V(g_choisit()==0); g_etat_t e; g_cherche(&e); V(e.echecs==1&&e.essai==0xFF);     // jamais confirme
  g_propose(1,5000,c); V(g_choisit()==1); g_confirme(1); V(g_choisit()==1&&g_choisit()==1);                                                                         // confirme
  c=ecrit(0,3,6000); g_propose(0,6000,c); F[G_OFF[0]+4000]^=1; V(g_choisit()==1);                                                                                  // image abimee
  for(int n=0;n<200;n++){ int k=n&1; c=ecrit(k,n,3000); g_propose(k,3000,c); V(g_choisit()==k); g_confirme(k); V(g_choisit()==k); }                                  // le journal tourne
  memcpy(G,F,sizeof F); int cas=0; uint32_t c0;
  for(int tour=0;tour<40;tour++){ for(int k=0;k<12;k++){ memcpy(F,G,sizeof F); srand(k*77+tour); coupe=k; int fini=!setjmp(jb); if(fini){ c0=g_crc(F+G_OFF[0],3000,0); g_propose(0,3000,c0); int r=g_choisit(); if(r==0)g_confirme(0); g_choisit(); } coupe=-1;
      int r=g_choisit(); V(r==0||r==1); g_confirme(r); V(g_choisit()==r||r==1); cas+=!fini; }                                                                       // toujours un emplacement valide
    g_propose(0,3000,g_crc(F+G_OFF[0],3000,0)); g_confirme(0); g_propose(1,3000,g_crc(F+G_OFF[1],3000,0)); g_confirme(1); memcpy(G,F,sizeof F); }
  printf("gardien OK, %d coupures de courant\n",cas); return 0; }

// Extension de stockage : vrais pilotes et vraie couche fichiers, face a des modeles de carte SD (SPI) et de memoires I2C.
// gcc -g -fsanitize=address,undefined -w -DLFS_NO_DEBUG -DLFS_NO_ERROR -DLFS_NO_WARN -DLFS_NO_ASSERT -o tx test/test_extension.c lfs/lfs.c lfs/lfs_util.c && ./tx
#include <stdio.h>
#include <stdlib.h>
#include <setjmp.h>
#include "../server.h"
#include "../extension.h"
static uint8_t date_t[7]={1,1,27,12,30,0,0}; static bool date_ok=true; bool hal_date(uint8_t h[7]){memcpy(h,date_t,7);return date_ok;}
#define VERIF(x) do{ if(!(x)){ printf("ECHEC ligne %d : %s\n",__LINE__,#x); exit(1);} }while(0)
void hal_send3(uint8_t a,uint8_t b,uint32_t c,int d){} void hal_prep(const uint8_t*a,size_t n,int l){} void hal_fire(uint32_t g){} void hal_echo_tx(uint32_t g,uint32_t l){}
bool hal_echo_rx(uint32_t t){return false;} int hal_recv(uint8_t*b,size_t m,uint32_t t){return -1;} void hal_wait(uint32_t u){} void hal_evt(uint8_t t,uint8_t p,uint32_t a,uint32_t b,const char*x){} void hal_heure(uint8_t h[7]){memset(h,1,7);}
static uint32_t ms; static uint32_t ext_ms(void){return ms++/50;}
static long coupe=-1; static jmp_buf jb; static void coup(void){ if(coupe>=0&&coupe--==0) longjmp(jb,1); }
// ---- carte SD : repond comme une vraie, octet par octet ----
#define SDM (16u<<20)
static uint8_t *S; static bool s_la=true,s_hc=true,s_cs,s_pret,s_app; static int s_init,s_defaut_sd; static uint8_t cm[6],rep[600]; static int nc,nr,pr,wr=-1,occ; static uint32_t wa; static uint8_t wb[515]; static long nlit,necr;
static void ext_cs(bool a){ s_cs=a; if(!a){nc=0;nr=pr=0;} } static bool lent; static void ext_vitesse(bool r){lent=!r;}
static void R1(uint8_t v){ rep[nr++]=0xFF; rep[nr++]=v; }
static uint8_t ext_spi(uint8_t v){ if(!s_la||!s_cs) return 0xFF; if(pr<nr) { uint8_t r=rep[pr++]; if(pr==nr)pr=nr=0; return r; } if(occ){occ--;return 0;}
  if(wr>=0){ if(wr==0){ if(v==0xFE)wr=1; return 0xFF; } wb[wr-1]=v; if(++wr==515){ wr=-1; if(s_defaut_sd&&!--s_defaut_sd){ rep[nr++]=0x0D; return 0xFF; } coup(); memcpy(S+wa*512,wb,512); necr++; rep[nr++]=0xE5; occ=5; } return 0xFF; }
  if(!nc&&(v&0xC0)!=0x40) return 0xFF; cm[nc++]=v; if(nc<6) return 0xFF; nc=0; uint32_t a=cm[1]<<24|cm[2]<<16|cm[3]<<8|cm[4]; int c=cm[0]&63; bool ap=s_app; s_app=false; uint32_t s=s_hc?a:a/512;
  if(c==0){VERIF(cm[5]==0x95&&lent);s_init=0;s_pret=false;R1(1);} else if(c==8){VERIF(cm[5]==0x87);R1(1);rep[nr++]=0;rep[nr++]=0;rep[nr++]=1;rep[nr++]=0xAA;} else if(c==55){s_app=true;R1(!s_pret);} else if(c==41&&ap){ if(++s_init>3)s_pret=true; R1(!s_pret);}
  else if(!s_pret) R1(5); else if(c==58){R1(0);rep[nr++]=s_hc?0xC0:0x80;rep[nr++]=0;rep[nr++]=0;rep[nr++]=0;} else if(c==16){VERIF(a==512);R1(0);} else if(c==13){R1(0);rep[nr++]=0;}
  else if(c==9){R1(0);rep[nr++]=0xFF;rep[nr++]=0xFE;uint8_t d[16]={0};if(s_hc){d[0]=0x40;uint32_t z=SDM/512/1024-1;d[7]=z>>16;d[8]=z>>8;d[9]=z;}else{uint32_t z=SDM/512/32-1;d[5]=9;d[6]=z>>10;d[7]=z>>2;d[8]=z<<6;d[9]=1;d[10]=1<<7;}memcpy(rep+nr,d,16);nr+=18;}
  else if(c==17){VERIF(s<SDM/512&&!lent);R1(0);rep[nr++]=0xFF;rep[nr++]=0xFE;memcpy(rep+nr,S+s*512,512);nr+=514;nlit++;} else if(c==24){VERIF(s<SDM/512&&(s_hc||a%512==0));R1(0);wa=s;wr=0;} else R1(4); return 0xFF; }
// ---- memoires I2C ----
static uint8_t I[8][65536]; static int i_nb=2, i_taille=65536;
static bool ext_i2c_lit(uint8_t a,uint16_t o,uint8_t*b,size_t n){ if(a<0x50||a>=0x50+i_nb)return false; for(size_t i=0;i<n;i++)b[i]=I[a-0x50][(o+i)%i_taille]; return true; }
static bool ext_i2c_ecrit(uint8_t a,uint16_t o,const uint8_t*b,size_t n){ if(a<0x50||a>=0x50+i_nb)return false; VERIF(n<=64&&o/64==(o+n-1)/64); coup(); memcpy(I[a-0x50]+o%i_taille,b,n); return true; }
static const struct lfs_config *la(void){ ext_blocs=0; return ext_detecte(R.ext,R.i2c)?&ext_cfg:NULL; }
void hal_ext_monte(void){ f_ext_monte(la()); } int hal_ext_formate(void){ const struct lfs_config*c=la(); return f_ext_formate(c,ext_blocs); } uint32_t hal_ext_ko(void){return ext_blocs*(ext_cfg.block_size/1024);}
// ---- memoire du Pico ----
static uint8_t F[688*4096]; static int br(const struct lfs_config*c,lfs_block_t b,lfs_off_t o,void*d,lfs_size_t n){memcpy(d,F+b*4096+o,n);return 0;} static int bp(const struct lfs_config*c,lfs_block_t b,lfs_off_t o,const void*d,lfs_size_t n){coup();memcpy(F+b*4096+o,d,n);return 0;} static int be(const struct lfs_config*c,lfs_block_t b){coup();memset(F+b*4096,255,4096);return 0;} static int bs(const struct lfs_config*c){return 0;}
static struct lfs_config N={.read=br,.prog=bp,.erase=be,.sync=bs,.read_size=1,.prog_size=256,.block_size=4096,.cache_size=512,.lookahead_size=128,.block_cycles=500};
static uint8_t buf[65536]; static uint32_t L;
static int J(int o,int n,const char*a,const char*b,uint32_t len){ travail_t j={0}; j.op=o;j.n=n;strcpy(j.a,a);strcpy(j.b,b);j.buf=buf;j.max=65536;j.len=len;j.fs=&N;int e=j_faire(&j);L=j.len;return e; }
static void met(const char*d,const char*f,int g,int n){ for(int i=0;i<n;i++)buf[i]=(g*31+i*7+(i>>8))&255; VERIF(!J(J_ECRIRE,0,d,f,n)); }
static bool lu(const char*d,const char*f,int g,int n){ if(J(J_LIRE,0,d,f,0)||(int)L!=n)return false; for(int i=0;i<n;i++)if(buf[i]!=((g*31+i*7+(i>>8))&255))return false; return true; }
static int deplace(const char*d){ int e,k=0; while(!(e=J(J_DEPLACE,!k,d,"",0))&&(buf[0]<<8|buf[1])){ VERIF(++k<50); } return e; }
static void tour(const char*nom,int grand){
  hal_ext_monte(); VERIF(f_ext==X_VIERGE); VERIF(J(J_DISQUE,1,"LOIN","",0)==E_DISQUE); VERIF(!J(J_EXT_FORMATE,0,"","",0)&&f_ext==X_PRET);
  VERIF(!J(J_DISQUE,1,"LOIN","",0)&&J(J_DISQUE,0,"LOIN","",0)==E_EXISTE&&J(J_DISQUE,1,"PRES","",0)==E_EXISTE); met("LOIN","A.BAS",1,3000); met("LOIN","B.DAT",2,grand); VERIF(lu("LOIN","A.BAS",1,3000)&&lu("LOIN","B.DAT",2,grand)&&lu("PRES","P.BAS",9,5000));
  struct lfs_info i; VERIF(lfs_stat(&fs,"LOIN",&i)<0&&lfs_stat(&fs2,"LOIN/A.BAS",&i)>=0);
  VERIF(!J(J_LISTE,0,"","",0)); buf[L]=0; VERIF(strstr(buf,"\"nom\":\"LOIN\",\"ext\":1")&&strstr(buf,"\"nom\":\"PRES\",\"ext\":0")); printf("%s : %.90s\n",nom,strstr(buf,"\"ext\":{"));
  // un poste ouvre, lit, ecrit et copie d'un volume a l'autre
  VERIF(!J(J_MONTE,2,"LOIN","",0)); uint8_t nl; char c1[40],c2[40]; VERIF(!f_chemin(3,"C       DAT",c1)&&!f_creer(c1,1,1,0,2,1)&&!f_ouvrir(c1,1,true,&nl)); ouvert_t*o=f_num(nl,1); for(int k=0;k<20;k++)VERIF(!f_ecrire(o,k*100,"0123456789012345678901234567890123456789012345678901234567890123456789012345678901234567890123456789",100)); VERIF(J(J_DEPLACE,1,"LOIN","",0)==E_OUVERT); VERIF(J(J_EXT_FORMATE,0,"","",0)==E_OUVERT); VERIF(!f_fermer(o)); VERIF(!f_copier("LOIN/C.DAT","PRES/C.DAT",1)); VERIF(!J(J_LIRE,0,"PRES","C.DAT",0)&&L==2128&&buf[128]=='0');
  // demontage, remontage ; deplacement dans les deux sens
  hal_ext_monte(); VERIF(f_ext==X_PRET&&lu("LOIN","B.DAT",2,grand)); VERIF(!deplace("LOIN")); VERIF(lfs_stat(&fs,"LOIN/A.BAS",&i)>=0&&lfs_stat(&fs2,"LOIN",&i)<0&&lu("LOIN","A.BAS",1,3000)&&lu("LOIN","B.DAT",2,grand)); VERIF(!deplace("LOIN")&&f_vol("LOIN")==&fs2&&lu("LOIN","B.DAT",2,grand));
  // coupures de courant pendant le deplacement : la disquette existe toujours, entiere
  static uint8_t F0[sizeof F],I0[sizeof I]; uint8_t*S0=malloc(SDM); int nb=0; for(int sens=0;sens<2;sens++){ if(sens)VERIF(!deplace("LOIN")); memcpy(F0,F,sizeof F);memcpy(I0,I,sizeof I);memcpy(S0,S,SDM); int k=0,pas=3;
  for(;;k+=pas,nb++){ memcpy(F,F0,sizeof F);memcpy(I,I0,sizeof I);memcpy(S,S0,SDM); wr=-1;occ=0;nr=pr=nc=0; f_init(&N); hal_ext_monte(); coupe=k; bool fini=!setjmp(jb); if(fini)VERIF(!deplace("LOIN")); coupe=-1; wr=-1;occ=0;nr=pr=nc=0; fs_ok=false; f_ext=X_ABSENT; f_init(&N); hal_ext_monte(); VERIF(fs_ok&&f_ext==X_PRET&&lu("LOIN","A.BAS",1,3000)&&lu("LOIN","B.DAT",2,grand)&&lu("PRES","P.BAS",9,5000)); if(fini)break; }
  memcpy(F,F0,sizeof F);memcpy(I,I0,sizeof I);memcpy(S,S0,SDM); f_init(&N); hal_ext_monte(); } VERIF(!deplace("LOIN"));
  free(S0); printf("%s : deplacement sur, %d coupures de courant\n",nom,nb); }
int main(void){ S=malloc(SDM); memset(F,255,sizeof F); f_init(&N); VERIF(fs_ok&&!J(J_DISQUE,0,"PRES","",0)); met("PRES","P.BAS",9,5000);
  R.ext=0; hal_ext_monte(); VERIF(f_ext==X_ABSENT); R.ext=1;
  for(int hc=1;hc>=0;hc--){ s_hc=hc; for(uint32_t i=0;i<SDM;i++)S[i]=i*7; uint8_t g[4096]; memcpy(g,S,4096); hal_ext_monte(); VERIF(f_ext==X_VIERGE&&!memcmp(g,S,4096)&&!necr); VERIF(sd_secteurs==SDM/512); tour(hc?"SD haute capacite":"SD ancienne",40000);
    s_defaut_sd=3; met("LOIN","D.DAT",3,6000); VERIF(lu("LOIN","D.DAT",3,6000)); s_la=false; VERIF(J(J_LIRE,0,"LOIN","A.BAS",0)); hal_ext_monte(); VERIF(f_ext==X_ABSENT&&J(J_LIRE,0,"LOIN","A.BAS",0)==E_ABSENT&&lu("PRES","P.BAS",9,5000)); s_la=true; hal_ext_monte(); VERIF(f_ext==X_PRET&&lu("LOIN","A.BAS",1,3000)); VERIF(!J(J_MONTE,2,"","",0)&&!J(J_OTE_DISQUE,0,"LOIN","",0)&&f_nextd==0); J(J_SUPPR,0,"PRES","C.DAT",0); necr=0; }
  printf("SD : secteur refuse puis repris, carte retiree et remise OK\n"); R.ext=2; for(int i=0;i<sizeof I;i++)((uint8_t*)I)[i]=i*5; VERIF(!J(J_EXT_MONTE,0,"","",0)==0); tour("2 x 24LC512",20000); VERIF(i2c_nb==2&&hal_ext_ko()==128);
  // pleine : l'erreur est propre
  int n=0,e; char nm[13]; do{ sprintf(nm,"P%d.DAT",n++); memset(buf,n,20000); e=J(J_ECRIRE,0,"LOIN",nm,20000); }while(!e); VERIF(e==E_PLEIN&&lu("LOIN","A.BAS",1,3000)); printf("I2C pleine apres %d fichiers de 20 Ko, anciens fichiers intacts\n",n-1);
  i_nb=1; i_taille=32768; R.i2c=32; memset(I,0,sizeof I); hal_ext_monte(); VERIF(f_ext==X_VIERGE&&hal_ext_ko()==32&&!J(J_EXT_FORMATE,0,"","",0)&&!J(J_MONTE,2,"","",0)&&!J(J_DISQUE,1,"MINI","",0)); met("MINI","A.BAS",4,2000); VERIF(lu("MINI","A.BAS",4,2000)); printf("24C256 seule OK\n");
  // sauvegardes datees : carte SD neuve, plusieurs jours, coupures de courant, restauration
  R.ext=1; s_hc=true; memset(S,0,SDM); hal_ext_monte(); VERIF(!J(J_EXT_FORMATE,0,"","",0)); VERIF(!J(J_DISQUE,0,"AUTRE","",0)&&!J(J_DISQUE,0,"VIDE","",0)); for(int g=0;g<12;g++){char n2[13];sprintf(n2,g&1?"F%d.BAS":"Z%d.DAT",g);met("AUTRE",n2,g,500+g*2500);}
  #define FOND() do{ uint32_t t=1000; while(sv.etat==SV_EN_COURS){ VERIF(!a_fond(t,100)); a_fond(t,5000); t+=10; } }while(0)
  VERIF(!sv_due()); R.sauve=1; VERIF(sv_due()); date_ok=false; VERIF(!sv_due()&&J(J_SV_LANCE,0,"","",0)==E_PARAM); date_ok=true; VERIF(!J(J_SV_LANCE,0,"","",0)&&sv.etat==SV_EN_COURS); FOND(); VERIF(sv.etat==SV_REPOS&&sv.fichiers>=13&&!sv_due());
  VERIF(!J(J_SV_LISTE,0,"","",0)); buf[L]=0; VERIF(strstr(buf,"[\"202701011230\",\"AUTRE\",\"PRES\"")&&strstr(buf,"\"VIDE\"")&&!strstr(buf,"LOIN")); J(J_LISTE,0,"","",0); buf[L]=0; VERIF(!strstr(buf,"sauve")); date_t[0]=2; VERIF(sv_due()); R.sauve=7; VERIF(!sv_due()); date_t[0]=8; VERIF(sv_due()); { uint8_t x1[7]={28,2,27},x2[7]={1,3,27},x3[7]={31,12,27},x4[7]={1,1,28},x5[7]={29,2,28},x6[7]={1,3,28}; VERIF(a_jour(x2)==a_jour(x1)+1&&a_jour(x4)==a_jour(x3)+1&&a_jour(x6)==a_jour(x5)+1); }
  met("AUTRE","F1.BAS",99,777); J(J_SUPPR,0,"AUTRE","Z2.DAT",0); { char der[17]=""; int n3=0; for(;;){ memcpy(buf,der,strlen(der)); int e3=J(J_SV_REND,0,"202701011230","AUTRE",strlen(der)); VERIF(!e3); if(!L)break; memcpy(der,buf,L);der[L]=0;n3++; } VERIF(n3==12); for(int g=0;g<12;g++){char n2[13];sprintf(n2,g&1?"F%d.BAS":"Z%d.DAT",g);VERIF(lu("AUTRE",n2,g,500+g*2500));} } VERIF(J(J_SV_REND,0,"202701011230","RIEN",0)==E_ABSENT&&J(J_SV_REND,0,"../x","AUTRE",0)==E_DISQUE);
  { uint8_t*S0=malloc(SDM); memcpy(S0,S,SDM); int c2=0; for(int k2=0;;k2+=7,c2++){ memcpy(S,S0,SDM); wr=-1;occ=0;nr=pr=nc=0; memset(&sv,0,sizeof sv); hal_ext_monte(); coupe=k2; bool fini=!setjmp(jb); if(fini){VERIF(!J(J_SV_LANCE,0,"","",0));FOND();} coupe=-1;wr=-1;occ=0;nr=pr=nc=0;f_ext=X_ABSENT;memset(&sv,0,sizeof sv);fs_ok=false;f_init(&N);hal_ext_monte(); VERIF(fs_ok&&f_ext==X_PRET); char n4[17]="";int nb=0; while(sv_suiv(&fs2,".sauve",LFS_TYPE_DIR,n4,sizeof n4))if(sv_est(n4)){ nb++; char r4[64]; struct lfs_info i4; for(int g=0;g<12;g++){sprintf(r4,g&1?".sauve/%s/AUTRE/F%d.BAS":".sauve/%s/AUTRE/Z%d.DAT",n4,g);VERIF(lfs_stat(&fs2,r4,&i4)>=0&&i4.size==500+g*2500);} } VERIF(nb==1+fini); if(fini)break; } free(S0); printf("sauvegarde : %d coupures de courant, jeux toujours entiers\n",c2); }
  R.copies=3; for(int j5=10;j5<16;j5++){ date_t[0]=j5; VERIF(!J(J_SV_LANCE,0,"","",0)); FOND(); VERIF(sv.etat==SV_REPOS); } { char n5[17]="";int nb=0;char pr5[17]=""; while(sv_suiv(&fs2,".sauve",LFS_TYPE_DIR,n5,sizeof n5))if(sv_est(n5)){if(!nb++)strcpy(pr5,n5);} VERIF(nb==3&&!strcmp(pr5,"202701131230")); VERIF(!J(J_SV_JETE,0,pr5,"",0)&&J(J_SV_JETE,0,"tmp","",0)==E_PARAM); } R.ext=0; hal_ext_monte(); VERIF(J(J_SV_LANCE,0,"","",0)==E_DISQUE); printf("sauvegarde : rotation, restauration OK\n");
  // historique : demi-heures, remise a zero des compteurs, renouvellement
  { extern int printf(const char*,...); date_t[0]=1;date_t[3]=8;date_t[4]=10; a_hist(false); postes[1].ord=2; qual[1].essais=1000;qual[1].echo=3;qual[1].d_som=17200;qual[1].d_nb=100; a_hist(false); J(J_HISTO,0,"","",0); hist_t*H=(hist_t*)buf; VERIF(L==20&&H->poste==1&&H->ord==2&&H->essais==1000&&H->echo==3&&H->delai==172&&H->quand%24==8); qual[1].essais=40;qual[1].echo=0; date_t[4]=40; a_hist(false); J(J_HISTO,0,"","",0); VERIF(L==40&&H[1].essais==40&&H[1].echo==0); for(int q=0;q<6000;q++){ qual[1].essais+=10; if((date_t[4]+=30)>59){date_t[4]-=60; if(++date_t[3]>23){date_t[3]=0; if(++date_t[0]>28){date_t[0]=1; if(++date_t[1]>12){date_t[1]=1;date_t[2]++;}}}} a_hist(false); } J(J_HISTO,0,"","",0); int n6=L/20; VERIF(n6>1000&&n6<=2400); for(int q=1;q<n6;q++)VERIF(H[q].quand>=H[q-1].quand&&H[q].essais==10); printf("historique : %d lignes, %u Ko OK\n",n6,L/1024); }
  // reglages
  reglages_t r; reg_defauts(&r); r.magic=REG_MAGIC; VERIF(reg_valide(&r)); reglages_t z=R; VERIF(!reg_pose(&r,"trame","5")&&!reg_pose(&r,"trame","40x")&&!reg_pose(&r,"rien","1")&&!reg_pose(&r,"nom","Nano Tete")&&!reg_pose(&r,"i2c","40")&&reg_pose(&r,"trame","55")&&r.trame==55&&reg_pose(&r,"fuseau","-16")&&r.fuseau==-16&&reg_pose(&r,"nom","salle-2")); r.essais=99; VERIF(!reg_valide(&r)); reglages_t d; reg_defauts(&d); d.magic=0; reglages_t q={ .horloge = 1, .debit = 500, .silence = 250, .trame = 80, .echo = 100, .fanions = 10, .essais = 6, .pause = 4000, .att_echo = 6000, .att_acquit = 12000, .bloc = 1024, .tete = 1, .trames = 1, .presence = 1, .voyant = 1, .ntp = 1, .ete = 1, .fuseau = 4, .sauve = 0, .copies = 5, .ext = 0, .i2c = 64, .nom = "nanotete" }; VERIF(!memcmp(&d,&q,sizeof d)); char js[2000]; VERIF(reg_json(&q,js,sizeof js)<1200); printf("reglages OK\n"); return 0; }

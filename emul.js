// ---- poste emule : 6809, TO7/70 et MO5, boitier nanoreseau ----
// Les memoires mortes viennent d'un vrai poste ou de fichiers de l'utilisateur : aucune n'est fournie.
const cyc0=[6,3,0,6,6,0,6,6,6,6,6,0,6,6,3,6, 0,0,2,2,0,0,5,9,0,2,3,0,3,2,8,6, 3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3, 4,4,4,4,5,5,5,5,0,5,3,6,20,11,0,19,
2,0,0,2,2,0,2,2,2,2,2,0,2,2,0,2, 2,0,0,2,2,0,2,2,2,2,2,0,2,2,0,2, 6,0,0,6,6,0,6,6,6,6,6,0,6,6,3,6, 7,0,0,7,7,0,7,7,7,7,7,0,7,7,4,7,
2,2,2,4,2,2,2,2,2,2,2,2,4,7,3,0, 4,4,4,6,4,4,4,4,4,4,4,4,6,7,5,5, 4,4,4,6,4,4,4,4,4,4,4,4,6,7,5,5, 5,5,5,7,5,5,5,5,5,5,5,5,7,8,6,6,
2,2,2,4,2,2,2,2,2,2,2,2,3,0,3,0, 4,4,4,6,4,4,4,4,4,4,4,4,5,5,5,5, 4,4,4,6,4,4,4,4,4,4,4,4,5,5,5,5, 5,5,5,7,5,5,5,5,5,5,5,5,6,6,6,6];
function cpu6809(rd,wr){
const R={a:0,b:0,x:0,y:0,u:0,s:0,pc:0,dp:0,cc:0x50,cyc:0,irq:0,attend:0};
const C=1,V=2,Z=4,N=8,I=16,H=32,F=64,E=128;
const rw=a=>rd(a)<<8|rd(a+1&65535),ww=(a,v)=>{wr(a,v>>8&255);wr(a+1&65535,v&255)};
const im=()=>{const v=rd(R.pc);R.pc=R.pc+1&65535;return v},iw=()=>im()<<8|im();
const nz=v=>{R.cc=R.cc&~(N|Z|V)|(v&128?N:0)|(v?0:Z);return v},nzw=v=>{R.cc=R.cc&~(N|Z|V)|(v&32768?N:0)|(v?0:Z);return v};
const ps=v=>{R.s=R.s-1&65535;wr(R.s,v)},pw=v=>{ps(v&255);ps(v>>8)},pl=()=>{const v=rd(R.s);R.s=R.s+1&65535;return v},plw=()=>pl()<<8|pl();
const add=(a,b,c)=>{const r=a+b+c;R.cc=R.cc&~(H|N|Z|V|C)|((a^b^r)&16?H:0)|(r&128?N:0)|(r&255?0:Z)|((a^r)&(b^r)&128?V:0)|(r&256?C:0);return r&255};
const sub=(a,b,c)=>{const r=a-b-c;R.cc=R.cc&~(N|Z|V|C)|(r&128?N:0)|(r&255?0:Z)|((a^b)&(a^r)&128?V:0)|(r&256?C:0);return r&255};
const subw=(a,b)=>{const r=a-b;R.cc=R.cc&~(N|Z|V|C)|(r&32768?N:0)|(r&65535?0:Z)|((a^b)&(a^r)&32768?V:0)|(r&65536?C:0);return r&65535};
const addw=(a,b)=>{const r=a+b;R.cc=R.cc&~(N|Z|V|C)|(r&32768?N:0)|(r&65535?0:Z)|((a^r)&(b^r)&32768?V:0)|(r&65536?C:0);return r&65535};
const D=()=>R.a<<8|R.b,sD=v=>{R.a=v>>8&255;R.b=v&255};
const RI=["x","y","u","s"];
function ix(){const p=im(),r=RI[p>>5&3];let a;if(!(p&128)){R.cyc+=1;return R[r]+((p&31)^16)-16&65535}
switch(p&15){case 0:a=R[r];R[r]=a+1&65535;R.cyc+=2;break;case 1:a=R[r];R[r]=a+2&65535;R.cyc+=3;break;case 2:a=R[r]=R[r]-1&65535;R.cyc+=2;break;case 3:a=R[r]=R[r]-2&65535;R.cyc+=3;break;
case 4:a=R[r];break;case 5:a=R[r]+(R.b<<24>>24);R.cyc+=1;break;case 6:a=R[r]+(R.a<<24>>24);R.cyc+=1;break;case 8:a=im()<<24>>24;a+=R[r];R.cyc+=1;break;case 9:a=iw()+R[r];R.cyc+=4;break;
case 11:a=R[r]+D();R.cyc+=4;break;case 12:a=im()<<24>>24;a+=R.pc;R.cyc+=1;break;case 13:a=iw();a+=R.pc;R.cyc+=5;break;case 15:a=iw();R.cyc+=2;break;default:a=R[r]}
a&=65535;if(p&16){a=rw(a);R.cyc+=3}return a}
const ea=m=>m==1?R.dp<<8|im():m==2?ix():iw();
const un=(o,v)=>{let r,c;switch(o){case 0:r=-v&255;R.cc=R.cc&~(N|Z|V|C)|(r&128?N:0)|(r?0:Z)|(v==128?V:0)|(v?C:0);return r;case 3:r=~v&255;nz(r);R.cc|=C;return r;case 4:r=v>>1;nz(r);break;
case 6:r=v>>1|(R.cc&C)<<7;c=R.cc&V;nz(r);R.cc=R.cc&~V|c;break;case 7:r=v>>1|v&128;c=R.cc&V;nz(r);R.cc=R.cc&~V|c;break;case 8:r=v<<1&255;nz(r);R.cc=R.cc&~(C|V)|v>>7|((v^v<<1)&128?V:0);return r;
case 9:r=(v<<1|R.cc&C)&255;nz(r);R.cc=R.cc&~(C|V)|v>>7|((v^v<<1)&128?V:0);return r;case 10:r=v-1&255;nz(r);if(v==128)R.cc|=V;return r;case 12:r=v+1&255;nz(r);if(v==127)R.cc|=V;return r;
case 13:return nz(v);case 15:nz(0);R.cc&=~C;return 0;default:return v}R.cc=R.cc&~C|v&1;return r};
const cond=c=>{const k=R.cc;let r;switch(c>>1){case 0:r=1;break;case 1:r=!(k&(C|Z));break;case 2:r=!(k&C);break;case 3:r=!(k&Z);break;case 4:r=!(k&V);break;case 5:r=!(k&N);break;case 6:r=!(k&N)==!(k&V);break;default:r=!(k&Z)&&!(k&N)==!(k&V)}return c&1?!r:r};
const gr=n=>[D(),R.x,R.y,R.u,R.s,R.pc,65535,65535,65280|R.a,65280|R.b,65280|R.cc,65280|R.dp][n]??65535;
const sr=(n,v)=>{switch(n){case 0:sD(v);break;case 1:R.x=v;break;case 2:R.y=v;break;case 3:R.u=v;break;case 4:R.s=v;break;case 5:R.pc=v;break;case 8:R.a=v&255;break;case 9:R.b=v&255;break;case 10:R.cc=v&255;break;case 11:R.dp=v&255}};
function psh(p,t,o){const w=v=>{R[t]=R[t]-1&65535;wr(R[t],v)},w2=v=>{w(v&255);w(v>>8);R.cyc+=2};if(p&128)w2(R.pc);if(p&64)w2(R[o]);if(p&32)w2(R.y);if(p&16)w2(R.x);for(const[b,r]of[[8,"dp"],[4,"b"],[2,"a"],[1,"cc"]])if(p&b){w(R[r]);R.cyc++}}
function pul(p,t,o){const w=()=>{const v=rd(R[t]);R[t]=R[t]+1&65535;return v},w2=()=>{R.cyc+=2;return w()<<8|w()};for(const[b,r]of[[1,"cc"],[2,"a"],[4,"b"],[8,"dp"]])if(p&b){R[r]=w();R.cyc++}if(p&16)R.x=w2();if(p&32)R.y=w2();if(p&64){const v=w2();R[o]=v}if(p&128)R.pc=w2()}
const inter=(v,m)=>{R.cc|=E;psh(255,"s","u");R.cc|=m;R.pc=rw(v)};
function al(o,m,r){ // 80-FF, page 0
const k=o&15,w=k==3||k>=12;if(k==13){if(r=="b"){const a=ea(m);ww(a,D());nzw(D());return}if(!m){const d=im()<<24>>24;pw(R.pc);R.pc=R.pc+d&65535}else{const a=ea(m);pw(R.pc);R.pc=a}return}
if(k==7){if(!m){im();return}const a=ea(m);wr(a,nz(R[r]));return}if(k==15){if(!m){iw();return}const a=ea(m),v=r=="a"?R.x:R.u;ww(a,v);nzw(v);return}
let v;if(!m)v=w?iw():im();else{const a=ea(m);v=w?rw(a):rd(a)}
switch(k){case 0:R[r]=sub(R[r],v,0);break;case 1:sub(R[r],v,0);break;case 2:R[r]=sub(R[r],v,R.cc&C);break;case 3:if(r=="a")sD(subw(D(),v));else sD(addw(D(),v));break;case 4:R[r]=nz(R[r]&v);break;case 5:nz(R[r]&v);break;case 6:R[r]=nz(v);break;
case 8:R[r]=nz(R[r]^v);break;case 9:R[r]=add(R[r],v,R.cc&C);break;case 10:R[r]=nz(R[r]|v);break;case 11:R[r]=add(R[r],v,0);break;case 12:if(r=="a")subw(R.x,v);else sD(nzw(v));break;case 14:if(r=="a")R.x=nzw(v);else R.u=nzw(v)}}
function pg2(p){let o=im();while(o==16||o==17)o=im();if(p==16&&o>=32&&o<48){const d=iw();R.cyc+=5;if(cond(o&15)){R.pc=R.pc+d&65535;R.cyc++}return}
if(o==63){R.cyc+=20;R.cc|=E;psh(255,"s","u");R.cyc-=12;R.pc=rw(p==16?0xFFF4:0xFFF2);return}
const m=o>>4&3,k=o&15;R.cyc+=cyc0[o]+1;if(o<128)return;if(o<192){if(k!=3&&k!=12&&k!=14&&k!=15)return;if(k==15){const a=ea(m),v=R.y;ww(a,v);nzw(v);return}const v=m?rw(ea(m)):iw();if(k==14){R.y=nzw(v);return}subw(p==16?(k==3?D():R.y):(k==3?R.u:R.s),v);return}
if(k==14)R.s=nzw(m?rw(ea(m)):iw());else if(k==15){const a=ea(m);ww(a,R.s);nzw(R.s)}}
function pas(){if(R.irq&&!(R.cc&I)){R.attend=0;inter(0xFFF8,I);R.cyc+=7;return}if(R.attend){R.cyc+=4;if(R.irq)R.attend=0;return}
const o=im();if(o==16||o==17){pg2(o);return}R.cyc+=cyc0[o];
if(o>=128){al(o,o>>4&3,o&64?"b":"a");return}
if(o>=32&&o<48){const d=im()<<24>>24;if(cond(o&15))R.pc=R.pc+d&65535;return}
if(o<16||o>=96){const m=o<16?1:o<112?2:3,k=o&15,a=ea(m);if(k==14){R.pc=a;return}if(k==1||k==2||k==5||k==11)return;const v=un(k,rd(a));if(k!=13)wr(a,v);return}
if(o>=64){const r=o<80?"a":"b";R[r]=un(o&15,R[r]);return}
switch(o){case 18:break;case 19:R.attend=1;break;case 22:{const d=iw();R.pc=R.pc+d&65535;break}case 23:{const d=iw();pw(R.pc);R.pc=R.pc+d&65535;break}
case 25:{let c=0;const h=R.a>>4,l=R.a&15;if(l>9||R.cc&H)c|=6;if(h>9||R.cc&C||h>8&&l>9)c|=96;const r=R.a+c,k=R.cc&C;R.a=nz(r&255);R.cc=R.cc&~C|(r&256?C:k);break}
case 26:R.cc|=im();break;case 28:R.cc&=im();break;case 29:R.a=R.b&128?255:0;nzw(D());break;case 30:{const p=im(),a=p>>4,b=p&15,x=gr(a),y=gr(b);sr(a,y);sr(b,x);break}case 31:{const p=im();sr(p&15,gr(p>>4));break}
case 48:case 49:case 50:case 51:{const a=ix();if(o==48){R.x=a;R.cc=R.cc&~Z|(a?0:Z)}else if(o==49){R.y=a;R.cc=R.cc&~Z|(a?0:Z)}else if(o==50)R.s=a;else R.u=a;break}
case 52:psh(im(),"s","u");break;case 53:pul(im(),"s","u");break;case 54:psh(im(),"u","s");break;case 55:pul(im(),"u","s");break;case 57:R.pc=plw();break;case 58:R.x=R.x+R.b&65535;break;
case 59:R.cc=pl();if(R.cc&E){R.cyc+=0;R.a=pl();R.b=pl();R.dp=pl();R.x=plw();R.y=plw();R.u=plw()}else R.cyc-=5;R.pc=plw();break;
case 60:R.cc&=im();R.attend=1;break;case 61:{const d=R.a*R.b;sD(d);R.cc=R.cc&~(Z|C)|(d?0:Z)|(d&128?C:0);break}case 63:R.cc|=E;psh(255,"s","u");R.cyc-=12;R.cc|=I|F;R.pc=rw(0xFFFA)}}
return{R,pas,rw,ww}}

// machine : "TO7" (TO7/70) ou "MO5" ; rom : {basic, moniteur, boitier} ; reseau(consigne, memoire, fin) : appel du serveur
function posteEmule(type,rom,num,reseau){
const mo=type=="MO5",vid=new Uint8Array(16384),ram=new Uint8Array(mo?32768:16384),bk=new Uint8Array(6*16384),car=new Uint8Array(65536),P=new Uint8Array(64),B=mo?0xA000:0xE000,NR=mo?0x1F00:0x5F00;
const tou=new Uint8Array(128),file=[];let banq=0,rel=0,ln=0,lc=0,tim=65536*8,lat=65535,timq=0,pause=0,plan=0,son=0,ech=[],et=0,vbl=0,anc=0;
vid.fill(0);const net=new Uint8Array(0x7C0);net.set(rom.boitier.subarray(0,0x7B0));
const io=a=>{const p=a&63;if(p==0x10)return 0x10;if(p==0x11)return 0;if(p==0x18)return num;if(p==0x12||p==0x13)return 0;
if(mo){if(p==0)return P[0]&0x5F|0x80;if(p==1){const k=P[1]>>1&63;return P[1]&0x7F|(tou[k]?0:0x80)}if(p==2)return P[2];if(p==3){const v=P[3]|(vbl?0x80:0);vbl=0;return v}if(p==11)return plan;if(p==12)return 255;if(p==13)return P[13]&63|0xC0;if(p==14)return 4;if(p==0x27)return ln>=56&&ln<256?0x80:0;return P[p]}
switch(p){case 0:return P[0]?P[0]|0x80:0;case 3:return P[3]|0x80;case 6:P[0]&=254;irqt();return tim>>11&255;case 7:P[0]&=254;irqt();return tim>>3&255;case 8:{const l=(P[9]&7)*8;let v=255;for(let i=0;i<8;i++)if(tou[l+i])v&=~(1<<i);return v}case 10:return ln<256?0:2;case 12:return 255;case 13:return P[13]&63|0xC0;case 14:return 4}return P[p]};
const irqt=()=>{if(!(P[0]&7)){P[0]&=0x7F;cpu.R.irq=0}};
const bip=v=>{if(v!=son){son=v;ech.push(cpu.R.cyc,v)}};
const iow=(a,v)=>{const p=a&63;if(p>=0x10&&p<0x20)return;if(mo){if(p==0)P[0]=v&0x5F;else if(p==1){P[1]=v&0x7F;bip(v&1?1:0)}else if(p==11)plan=v;else P[p]=v;return}
if(p==3)P[3]=v&0x7D;else if(p==1){P[1]=v;bip(v&8?1:0)}else if(p==5){P[5]=v;if(v&1)tim=(lat+1)*8}else if(p==6)lat=lat&255|v<<8;else if(p==7)lat=lat&0xFF00|v;else if(p==9){P[9]=v;const k={8:0,16:1,0xE0:2,0xA0:4,0x60:3,0x20:5}[v&0xF8];if(k!=null)banq=k*16384}else P[p]=v};
const rd=mo?a=>a<0x2000?vid[(P[0]&1?0:8192)+a]:a<0xA000?ram[a-0x2000]:a<0xA7C0?net[a-0xA000]:a<0xA800?io(a):a<0xB000?0:a<0xF000?(plan&4?car[(plan&3)*16384+a-0xB000]:a<0xC000?0:rom.basic[a-0xC000]):rom.moniteur[a-0xF000]
:a=>a<0x4000?rom.basic[a]:a<0x6000?vid[(P[3]&1?0:8192)+a-0x4000]:a<0xA000?ram[a-0x6000]:a<0xE000?bk[banq+a-0xA000]:a<0xE7C0?net[a-0xE000]:a<0xE800?io(a):rom.moniteur[a-0xE800];
const wr=mo?(a,v)=>{if(a<0x2000)vid[(P[0]&1?0:8192)+a]=v;else if(a<0xA000)ram[a-0x2000]=v;else if(a>=0xA7C0&&a<0xA800)iow(a,v);else if(a>=0xB000&&a<0xF000&&plan&8)car[(plan&3)*16384+a-0xB000]=v}
:(a,v)=>{if(a<0x4000)return;if(a<0x6000)vid[(P[3]&1?0:8192)+a-0x4000]=v;else if(a<0xA000)ram[a-0x6000]=v;else if(a<0xE000)bk[banq+a-0xA000]=v;else if(a>=0xE7C0&&a<0xE800)iow(a,v)};
const cpu=cpu6809(rd,wr),R=cpu.R;const port=mo?0:3;
const page=(n,f)=>{const s=P[port];if(n)P[port]=n==1?s|1:s&~1;const r=f();P[port]=s;return r};           // 1 : forme, 2 : couleur
const adr=(pg,a)=>!mo&&pg?a+0x4000&65535:a;
const lit=(pg,a,n)=>page(pg,()=>{const o=new Uint8Array(n);for(let i=0;i<n;i++)o[i]=rd(adr(pg,a+i&65535));return o}),ecr=(pg,a,d)=>page(pg,()=>{for(let i=0;i<d.length;i++)wr(adr(pg,a+i&65535),d[i])});
// consigne courante, rangee dans la memoire du boitier
const range=c=>page(1,()=>{for(let i=0;i<61;i++)wr(NR+0x60+i,c[i]||0)});
function sousprog(a,lim=3e6){const s={...R};R.cc|=0x50;R.s=R.s-2&65535;cpu.ww(R.s,B+0x7B0);R.pc=a;net[0x7B0]=0x12;const f=R.cyc+lim;while(R.pc!=B+0x7B0&&R.cyc<f)cpu.pas();const ok=R.pc==B+0x7B0,c=R.cyc;Object.assign(R,s);R.cyc=c;return ok}
// le serveur a repondu : suite d'operations a faire dans le poste
function execute(o){let i=0,saut=-1;while(i<o.length){const k=o[i++];if(k==87){const pg=o[i],a=o[i+1]<<8|o[i+2],n=o[i+3]<<8|o[i+4];ecr(pg,a,o.subarray(i+5,i+5+n));i+=5+n}
else if(k==67){const n=o[i++],c=o.subarray(i,i+n);i+=n;const t=c[0]&0x3F;range(c);
if(t==2){if(c[9]==0x7E)saut=c[10]<<8|c[11];else if(c[9]==0x1A&&c[15]==0x7E){saut=c[16]<<8|c[17];R.cc=255;R.s=c[13]<<8|c[14]}else page(1,()=>sousprog(NR+0x69))}
else if(t==6)page(1,()=>{const a=cpu.rw(NR+0xF4),n=rd(a);for(let j=0;j<n;j++)wr(a+1+j&65535,c[9+j]||0)})
}else break}return saut}
const X={type,num,R,cpu,lit,ecr,file,tou,vid,execute,sousprog,rd,wr,attente:false,appels:0,
// charge et lance un module, comme un ordre du serveur ; d : lecteur, n : nom sur 11 caracteres
async module(d,n){const c=new Uint8Array(24);c.set([9,55,0,0,0,0,0,mo?1:2,0,d]);for(let i=0;i<11;i++)c[10+i]=n.charCodeAt(i);const g=++et;file.length=0;X.attente=true;try{const o=await reseau(c,new Uint8Array(0));if(g!=et)return;const s=execute(o);if(s>=0){R.cc=255;R.s=mo?0x20CC:0x60CC;R.pc=s;R.attend=0}}finally{if(g==et)X.attente=false}},
affiche(t){for(let i=0;i<2e5&&!X.attente&&R.pc>=(mo?0xF000:0xE800);i++)X.marche(1);for(const k of t){net.set(mo?[0xC6,k,0x3F,2,0x39]:[0xC6,k,0xBD,0xE8,3,0x39],0x7B4);sousprog(B+0x7B4)}},
raz(){vid.fill(0);bk.fill(0);car.fill(0);R.pc=cpu.rw(0xFFFE);R.cc=0x50;R.dp=0;R.irq=0;R.attend=0;X.attente=false;pause=0;file.length=0;plan=0;P.fill(0);et++;ram.fill(0);P[9]=15;banq=0;tim=65536*8;lat=65535},
touche(k){file.push(k)},
// CNT-C, pris en debut d'instruction du BASIC comme le fait le serveur pour un vrai poste ; sinon, comme une touche
stop(){file.length=0;if(mo){if(!(plan&4)&&rom.basic[0x4A5]==0x0F&&rom.basic[0x4A6]==0x79&&rd(0x21AC)==0x0C){const f=R.cyc+2e5;while(R.cyc<f&&!X.attente){X.marche(1);if(R.pc==0x21AC&&cpu.rw(R.s)==0xDF5C){R.pc=0xC4A5;return}}}tou[0x35]=tou[0x32]=1;rel=15;return}
if(rom.basic[0x542]==0x0F&&rd(0x6294)==0x39){const g=[0x6294,0x6295,0x6296].map(rd);[0x7E,5,0x42].forEach((v,i)=>wr(0x6294+i,v));const f=R.cyc+60000;while(R.cyc<f&&R.pc!=0x542)cpu.pas();const ok=R.pc==0x542;g.forEach((v,i)=>wr(0x6294+i,v));if(ok)return}file.push(3)},
car:mo?0x205D:0x6072,
// le BASIC est-il en train de tourner (programme ou attente d'une commande) ?
basic(){for(let i=0;i<30000&&!X.attente;i++){X.marche(1);if(mo?R.pc>=0xC000&&R.pc<0xF000&&!(plan&4):R.pc<0x4000)return true}return X.attente},
// fait tourner n cycles ; s'arrete pendant un appel du serveur
marche(n){const f=R.cyc+n;while(R.cyc<f){if(X.attente){R.cyc=f;break}const av=R.cyc;
if(R.pc==B+0x67C){appel();continue}if(R.pc==B+0x41B){R.pc=cpu.rw(R.s);R.s=R.s+2&65535;continue}
cpu.pas();const d=R.cyc-av;lc+=d;if(lc>=64){lc-=64;if(++ln>=312){ln=0;if(mo){vbl=1;R.irq=1;timq=200}cle()}}
if(mo){if(timq>0&&(timq-=d)<=0||R.cc&16)R.irq=0}else{if(timq>0&&(timq-=d)<=0){P[0]&=254;irqt()}if(!(P[5]&1)){tim-=P[5]&4?d:d*8;if(tim<=0){timq=100;P[0]|=0x81;R.irq=1;do tim+=(lat+1)*8;while(tim<=0)}}}}},
sons(){const e=ech;ech=[];return e},get son(){return son}};
function cle(){if(rel>0&&!--rel)tou.fill(0);if(pause>0){pause--;return}if(file.length&&!rd(X.car)){const k=file.shift();wr(X.car,k);pause=k==13?6:1}}
function appel(){const x=R.x,n=rd(x),dest=rd(x+1&65535),c=new Uint8Array(64);for(let i=0;i<n&&i<60;i++)c[i]=rd(x+2+i&65535);const t=page(1,()=>cpu.rw(NR+0xF6));c[7]=t>>8||(mo?1:2);c[8]=t&255;const l=Math.min(60,n-1+3&~3);
const fin=s=>{X.attente=false;R.pc=cpu.rw(R.s);R.s=R.s+2&65535;wr(mo?0x2057:0x6057,0);if(s>=0)R.pc=s;else R.cc&=~1};
X.appels++;X.attente=true;const g=et;range(c);
if(dest){X.attente=false;R.pc=cpu.rw(R.s);R.s=R.s+2&65535;R.cc|=1;if(X.refus)X.refus(dest);return}
const nb=c[2]<<8|c[3],dn=nb&&nb<=16384&&(c[0]&63)>1?lit(c[4],c[5]<<8|c[6],nb):new Uint8Array(0);
reseau(c.subarray(0,l),dn).then(o=>{if(g==et)fin(execute(o))},e=>{if(g!=et)return;X.attente=false;if(X.panne)X.panne(e);setTimeout(()=>{if(g==et)X.attente=false},800);X.attente=true})}
return X}

// ---- la page du poste emule ----
const EM={p:null,num:31,rom:{},vit:1,t:0,son:null,vu:0,info:""};
const EMZ={TO7:[0x4000,0x7B0,0x1800],MO5:[0x3000,0x7B0,0x1000]},EMN={TO7:"TO7/70",MO5:"MO5"};
const emBase=()=>new Promise((ok,non)=>{const r=indexedDB.open("nanotete",1);r.onupgradeneeded=()=>r.result.createObjectStore("rom");r.onsuccess=()=>ok(r.result);r.onerror=()=>non(r.error)});
const emRange=async(k,v)=>{const b=await emBase();return new Promise((ok,non)=>{const t=b.transaction("rom",v===undefined?"readonly":"readwrite").objectStore("rom"),r=v===undefined?t.get(k):t.put(v,k);r.onsuccess=()=>{b.close();ok(r.result)};r.onerror=()=>{b.close();non(r.error)}})};
// un seul bloc : basic, boitier, moniteur ; sa longueur dit la machine
function emVerifie(b){const t=Object.keys(EMZ).find(t=>EMZ[t].reduce((a,c)=>a+c)==b.length);if(!t)throw Error("Ce fichier n'est pas un jeu de mémoires mortes enregistré par cette page");const[x,y]=EMZ[t],o={basic:b.slice(0,x),boitier:b.slice(x,x+y),moniteur:b.slice(x+y)};
const voit=(a,i,l)=>l.every((v,k)=>a[i+k]==v);if(!voit(o.boitier,0,[0x52,0x45,0x43,0x2F]))throw Error("Le boîtier nanoréseau n'a pas été reconnu");if(!(t=="TO7"?voit(o.moniteur,0x9AF,[0xD6,0x72,0x27]):voit(o.moniteur,0x1FD,[0x0D,0x5D,0x26])))throw Error("Le moniteur de la machine n'a pas été reconnu");
if(!(t=="TO7"?voit(o.basic,1,[0x42,0x41,0x53,0x49,0x43]):voit(o.basic,0x2FE0,[0x3F,0x44,0x4F])))throw Error(t=="TO7"?"La cartouche BASIC n'est pas en place dans ce TO7/70":"Le BASIC de ce MO5 est masqué : ramène-le au menu, puis recommence");return[t,o]}
async function emAjoute(b){const[t,o]=emVerifie(b);await emRange(t,b);EM.rom[t]=o;emEtat();return t}
async function emCopie(n){const p=postes.find(x=>x.n==n);if(!p||p.emule)throw Error("Choisis un vrai poste");const t=p.ord==1?"MO5":p.ord==2?"TO7":"";if(!t)throw Error("La copie marche depuis un TO7/70 ou un MO5");
const Z=EMZ[t],A=t=="MO5"?[0xC000,0xA000,0xF000]:[0,0xE000,0xE800],tot=Z.reduce((a,c)=>a+c),o=new Uint8Array(tot);let f=0;for(let i=0;i<3;i++)for(let a=0;a<Z[i];){const k=Math.min(2000,Z[i]-a),d=A[i]+a;let b,e;for(let r=0;r<5&&!b;r++)try{b=new Uint8Array(await(await ordre("script",{p:n},Uint8Array.from([76,0,d>>8,d&255,k>>8,k&255]))).arrayBuffer());if(b.length!=k)b=0}catch(x){e=x}
if(!b)throw e||Error("Le poste ne répond pas");o.set(b,f);f+=k;a+=k;$("emri").textContent=`Copie : ${Math.round(100*f/tot)} %`}$("emri").textContent="";return emAjoute(o)}
function emDit(t,err){EM.info=t;$("eminfo").textContent=t;$("eminfo").classList.toggle("ko",!!err)}
function emEtat(){const t=$("emt").value,la=!!EM.rom[t],on=!!EM.p;$("emgo").textContent=on?"Éteindre":"Allumer";$("emgo").disabled=!on&&!la;for(const i of["emt","emn"])$(i).disabled=on;for(const i of["emstop","emraz"])$(i).disabled=!on;$("emrom").hidden=la&&!EM.ouvre;
$("emrs").textContent=Object.keys(EMZ).map(k=>`${EMN[k]} : ${EM.rom[k]?"prêt":"à copier"}`).join(" ; ")+".";$("emexp").disabled=!la;if(!on&&!la)emDit(`Il faut d'abord copier les mémoires mortes d'un ${EMN[t]}.`);else if(!on)emDit("Éteint")}
function emListe(){const l=postes.filter(p=>!p.emule&&(p.ord==1||p.ord==2)),k=l.map(p=>p.n+"/"+p.ord).join(),s=$("emr");if(s.vu===k)return;s.vu=k;s.replaceChildren(...l.map(p=>new Option(`poste ${p.n}, ${M[p.ord]}`,p.n)));$("emcop").disabled=!l.length}
function emServeur(n){return async(c,d)=>{const b=new Uint8Array(1+c.length+d.length);b[0]=c.length;b.set(c,1);b.set(d,1+c.length);for(let k=0;;k++){const r=await fetch("/poste?p="+n,{method:"POST",headers:{"X-NanoTete":"1"},body:b});if(r.status==503&&k<60){await pause(60);continue}
EM.vu=Date.now();if(!r.ok){const t=(await r.text()).trim();throw Error(t=="132"?"pris":t=="-1"?"Le réseau est arrêté sur le serveur":"Refus du serveur ("+t+")")}return new Uint8Array(await r.arrayBuffer())}}}
function emAllume(){const t=$("emt").value,n=+$("emn").value;if(postes.some(p=>p.n==n&&!p.emule))throw Error(`Le numéro ${n} est celui d'un vrai poste : choisis-en un autre`);const p=posteEmule(t,EM.rom[t],n,emServeur(n));
p.panne=e=>{if(e.message=="pris"){emEteint();emDit(`Le numéro ${n} est pris par un vrai poste ou une autre page.`,1)}else emDit(e instanceof TypeError?"Le Pico ne répond pas, nouvel essai…":e.message+", nouvel essai…",1)};
p.refus=d=>emDit(`Liaison directe avec le poste ${d} refusée : un poste émulé ne parle qu'au serveur.`,1);p.raz();EM.p=p;EM.num=n;EM.t=performance.now();emEtat();emDit(`${EMN[t]} numéro ${n}`+(t=="TO7"?" : tape 1 pour le BASIC":""));$("emz").focus()}
function emEteint(){const n=EM.num;if(!EM.p)return;EM.p=null;fetch(`/poste?p=${n}&fin=1`,{method:"POST",headers:{"X-NanoTete":"1"},keepalive:true}).catch(()=>0);$("emc").getContext("2d").clearRect(0,0,320,200);emEtat()}
// ce que les autres pages demandent a ce poste (Classe, Prise en main...) est fait ici
async function emOrdre(u,a,b){const p=EM.p,rep=x=>new Response(x);switch(u){case"ecran":return rep(new Blob([p.vid.slice(0,8000),p.vid.slice(8192,16192)]));
case"programme":{const d=D||(D=await(await va("/disques")).json()),l=d.montage.indexOf(a.d);if(l<0)throw Error("Cette disquette n'est pas dans un lecteur");if(!p.basic())throw Error("Mets d'abord le poste émulé au BASIC (A dans le menu)");p.stop();await pause(900);for(const c of`RUN"${l+1}:${a.f}"\r`)p.touche(c.charCodeAt(0));return rep("0")}
case"module":{const d=D||(D=await(await va("/disques")).json()),l=d.montage.indexOf(a.d),[x,y]=a.f.split(".");if(l<0)throw Error("Cette disquette n'est pas dans un lecteur");await p.module(l+1,x.padEnd(8)+(y||"").padEnd(3));return rep("0")}
case"message":p.affiche(b);return rep("0");case"stop":p.stop();return rep("0");case"tele":{for(const k of b||[])p.touche(k);const l=p.rd(p.type=="MO5"?0x201B:0x601B);let m=+a.m;if(l<25)m|=1<<l;const o=[new Uint8Array([(b||[]).length,l,0,0,m>>>24,m>>>16&255,m>>>8&255,m&255])];for(let i=0;i<25;i++)if(m>>i&1)o.push(p.vid.slice(i*320,i*320+320),p.vid.slice(8192+i*320,8512+i*320));return rep(new Blob(o))}}
throw Error("Impossible sur un poste émulé")}
function emSon(p,c0,c1){const A=EM.son,e=p.sons();if(!A||EM.vit!=1)return;const n=Math.round((c1-c0)*.022050),B=A.createBuffer(1,Math.max(1,n),22050),d=B.getChannelData(0);let i=0,v=EM.niv||0;for(let k=0;k<n;k++){const c=c0+k/.02205;while(i<e.length&&e[i]<=c){v=e[i+1];i+=2}d[k]=v?.08:-.08}EM.niv=p.son;if(!e.length){if(!EM.muet){EM.muet=1;d.fill(0)}else return}else EM.muet=0;
const s=A.createBufferSource();s.buffer=B;s.connect(A.destination);if(!(EM.ts>A.currentTime))EM.ts=A.currentTime+.05;s.start(EM.ts);EM.ts+=n/22050}
function emBat(){const p=EM.p,t=performance.now();if(!p)return;const dt=Math.min(t-EM.t,1000);EM.t=t;const c0=p.R.cyc;if(EM.vit)p.marche(dt*1000*EM.vit);else for(const f=t+14;performance.now()<f&&!p.attente;)p.marche(20000);emSon(p,c0,p.R.cyc);
if(vue=="emul"&&!document.hidden&&t-(EM.td||0)>35){EM.td=t;dessine($("emc"),p.vid,p.vid.subarray(8192),p.type=="MO5"?1:2)}}
function emTouche(e){const p=EM.p;if(!p||e.isComposing||e.key=="Dead")return;if((e.ctrlKey||e.metaKey)&&!e.altKey){if(e.key=="c"){e.preventDefault();p.stop()}return}if(e.key=="Escape"){if(document.fullscreenElement)return;e.preventDefault();p.stop();return}
if(e.key=="Backspace"){e.preventDefault();p.touche(8);p.touche(29);return}if(KT[e.key]){e.preventDefault();p.touche(KT[e.key]);return}if(e.key.length==1){e.preventDefault();emTexte(e.key)}}
function emTexte(t){const m=$("emmaj").getAttribute("aria-pressed")=="true";for(const b of versTO(m?t.normalize("NFD").replace(/[\u0300-\u036f]/g,"").toUpperCase():t))if(b!=10)EM.p.touche(b)}
async function emInit(){const s=$("emn");for(let i=1;i<32;i++)s.append(new Option("numéro "+i,i));s.value=store("emnum")||31;$("emt").value=store("emtype")||"TO7";for(const t in EMZ)try{const b=await emRange(t);if(b)EM.rom[t]=emVerifie(b)[1]}catch(e){}
$("emt").onchange=()=>{store("emtype",$("emt").value);emEtat()};s.onchange=()=>store("emnum",s.value);$("emgo").onclick=fait(()=>EM.p?emEteint():emAllume());$("emraz").onclick=()=>{EM.p.raz();$("emz").focus()};$("emstop").onclick=()=>{EM.p.stop();$("emz").focus()};
$("emv").onchange=()=>{EM.vit=+$("emv").value;$("emz").focus()};$("emson").onclick=()=>{const b=$("emson"),v=!EM.son;if(v)EM.son=new AudioContext;else{EM.son.close();EM.son=null}b.setAttribute("aria-pressed",v);$("emz").focus()};$("emplein").onclick=()=>{$("emz").requestFullscreen();$("emz").focus()};
$("emmaj").onclick=()=>{const b=$("emmaj"),v=b.getAttribute("aria-pressed")!="true";b.setAttribute("aria-pressed",v);b.textContent=v?"Majuscules":"Minuscules";$("emz").focus()};$("emz").onkeydown=emTouche;
document.addEventListener("paste",e=>{if(vue!="emul"||document.activeElement!=$("emz")||!EM.p)return;e.preventDefault();emTexte(e.clipboardData.getData("text"))});
$("emcop").onclick=fait(async()=>{const b=$("emcop");b.disabled=true;try{const t=await emCopie($("emr").value);$("emt").value=t;store("emtype",t);emEtat();avis(EMN[t]+" copié : tu peux l'allumer")}finally{b.disabled=false;$("emri").textContent=""}});
$("emouv").onclick=()=>$("emimp").click();$("emimp").onchange=fait(async()=>{const f=$("emimp").files[0];$("emimp").value="";if(!f)return;const t=await emAjoute(new Uint8Array(await f.arrayBuffer()));$("emt").value=t;emEtat();avis(EMN[t]+" chargé")});
$("emexp").onclick=fait(async()=>{const t=$("emt").value,l=el("a");l.href=URL.createObjectURL(new Blob([await emRange(t)]));l.download=t=="MO5"?"mo5.rom":"to7-70.rom";l.click()});$("emmem").onclick=()=>{EM.ouvre=!EM.ouvre;emEtat()};
emEtat();setInterval(emBat,20);setInterval(()=>{if(EM.p&&Date.now()-EM.vu>4500){EM.vu=Date.now();fetch("/poste?p="+EM.num,{method:"POST",headers:{"X-NanoTete":"1"}}).catch(()=>0)}},1500);addEventListener("pagehide",emEteint)}

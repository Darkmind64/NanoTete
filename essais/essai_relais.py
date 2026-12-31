# Essai complet : TO7/70 virtuel, vrai relais, fausses reponses de l'IA et d'Internet. Resultat : ecrans.png
# Demande Pillow (pip install pillow) et disques/SYSTEME (systeme.py)
import subprocess,sys,time,os,json,shutil,threading,urllib.request,tempfile
from http.server import *
from PIL import Image
ICI=os.path.dirname(os.path.abspath(__file__)); os.chdir(ICI); sys.path.insert(0,ICI+'/..'); sys.dont_write_bytecode=True; T=tempfile.mkdtemp(); open(T+'/cle.txt','w').write('secret12'); os.environ.update(NANOTETE=T,NANOTETE_HOTE='127.0.0.1:8099')
import relais as X
vus=[]
class O(BaseHTTPRequestHandler):
    def do_POST(s):
        d=json.loads(s.rfile.read(int(s.headers['Content-Length']))); vus.append(d); time.sleep(2)
        t="## Le Soleil\nLe Soleil est une **étoile** âgée d'environ 4,6 milliards d'années. Elle est située à 150 millions de kilomètres de la Terre, et sa lumière met « 8 minutes » à nous parvenir.\n\n- cœur : 15 millions °C\n- surface : 5500 °C, ce qui est déjà très chaud pour un être humain\n"+"\n".join(f"Ligne {i} : ça continue" for i in range(16)) if len(vus)==1 else "Bien sûr, la Lune est plus près."
        b=json.dumps({'message':{'content':t}}).encode(); s.send_response(200); s.send_header('Content-Length',str(len(b))); s.end_headers(); s.wfile.write(b)
    def log_message(s,*a): pass
threading.Thread(target=HTTPServer(('127.0.0.1',8098),O).serve_forever,daemon=True).start()
json.dump({'ollama':'http://127.0.0.1:8098'},open(T+'/relais.json','w'))
def web(u,delai=15):
    if 'geocoding' in u: return json.dumps({'results':[{'name':'Guéret','latitude':46.1,'longitude':1.8,'country_code':'FR','admin2':'Creuse'}]}).encode()
    if 'forecast' in u: return json.dumps({'current':{'temperature_2m':3.4,'apparent_temperature':-0.6,'weather_code':61,'wind_speed_10m':18.2},'daily':{'time':['2026-12-31','2027-01-01','2027-01-02','2027-01-03'],'weather_code':[61,3,71,0],'temperature_2m_max':[6.2,7,2,None],'temperature_2m_min':[1,2,-3,-5],'precipitation_probability_max':[80,20,60,0],'sunrise':['2026-12-31T08:32']*4,'sunset':['2026-12-31T17:12']*4}}).encode()
    if 'rss' in u: return ('<rss><channel><title>Essai Info</title>'+''.join(f'<item><title>Titre numéro {i} : l&#39;événement à suivre aujourd’hui</title></item>' for i in range(9))+'</channel></rss>').encode()
X.web=web
X.imprime=lambda src,titre,imprimante='',copies=1:print('PAPIER',titre,os.path.getsize(src),copies)
A=[]
for d in('SYSTEME','RESEAU'):
    for f in sorted(os.listdir('../disques/'+d)): A+=['i',d,f'../disques/{d}/{f}']
p=subprocess.Popen(['./emu','t','1']+A+['m','1','SYSTEME','m','2','RESEAU','r','1.5','K','47','r','1','k','A','r','6','S','8099','150'],stdout=open('web.log','w'))
time.sleep(5); threading.Thread(target=X.boucle,args=(140,),daemon=True).start(); time.sleep(2)
def http(u,b=b''): return urllib.request.urlopen(urllib.request.Request('http://127.0.0.1:8099/'+u,data=b,headers={'X-Cle':'secret12'}),timeout=20).read()
n=0
def photo():
    global n; b=http('ecran?p=1'); im=Image.new('RGB',(320,200)); f,c=b[:8000],b[8000:]
    for a in range(8000):
        k=c[a]; e,g=X.PAL[k&7|(~k&128)>>4],X.PAL[k>>3&7|(~k&64)>>3]
        for z in range(8): im.putpixel((a%40*8+z,a//40),g if f[a]>>(7-z)&1 else e)
    im.resize((480,300)).save(T+f'/r{n}.png'); n+=1
def tape(t):
    b=X.vers_to(t).replace(b'|',b'\r')
    while b:
        r=http('tele?p=1&m=0&c=0',b[:14]); b=b[r[0]:]; time.sleep(.1)
try:
    photo(); tape('A'); time.sleep(5); tape("Quel âge a le Soleil ?|"); time.sleep(1.5); photo(); time.sleep(6); photo(); tape(' '); time.sleep(2); photo(); tape("Et la Lune ?|"); time.sleep(7); photo(); tape('|'); time.sleep(6)
    tape('B'); time.sleep(5); photo(); tape('1'); time.sleep(5); photo(); tape(' '); time.sleep(2); tape('4'); time.sleep(1); tape('Guéret|'); time.sleep(5); photo(); tape(' '); time.sleep(2); tape('2'); time.sleep(5); photo(); tape(' '); time.sleep(2); tape('3'); time.sleep(4); photo()
    http('imprime?d=RESEAU&f=MENU.DAT&m=0&x=2&i=1'); time.sleep(3); http('imprime?d=RESEAU&f=DESSIN.MAP&m=0&x=1&i=0'); time.sleep(4)
finally: p.kill()
print('questions',[[m['content'][:40] for m in v['messages'][1:]] for v in vus]); print(open(T+'/relais.log').read()); print(sorted(os.listdir(T+'/impressions')))
W=Image.new('RGB',(4*490,((n+3)//4)*310),(90,90,90))
for i in range(n): W.paste(Image.open(T+f'/r{i}.png'),(i%4*490,i//4*310))
W.save('ecrans.png')

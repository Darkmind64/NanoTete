import sys,os,datetime as dt; sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),'..'))
import relais as X, tempfile
T=tempfile.mkdtemp()+'/'; R=os.path.join(os.path.dirname(os.path.abspath(__file__)),'..'); D=next(d for d in (R+'/disques',R+'/../disques') if os.path.exists(d+'/RESEAU'))
J=lambda *a: dt.datetime(*a)
ics='''BEGIN:VCALENDAR
BEGIN:VEVENT
UID:a
DTSTART;TZID=Europe/Paris:20261201T090000
RRULE:FREQ=WEEKLY;BYDAY=TU,TH
EXDATE;TZID=Europe/Paris:20261231T090000
SUMMARY:Réunion\\, hebdo
BEGIN:VALARM
DTSTART:19990101T000000Z
END:VALARM
END:VEVENT
BEGIN:VEVENT
UID:a
RECURRENCE-ID;TZID=Europe/Paris:20270105T090000
DTSTART;TZID=Europe/Paris:20270105T140000
SUMMARY:Réunion décalée
END:VEVENT
BEGIN:VEVENT
UID:b
DTSTART;VALUE=DATE:19800102
RRULE:FREQ=YEARLY
SUMMARY:Anniversaire très long pour voir si la lig
 ne pliée revient bien
END:VEVENT
BEGIN:VEVENT
UID:c
DTSTART;VALUE=DATE:20261001
RRULE:FREQ=MONTHLY;BYDAY=1SA
SUMMARY:Premier samedi
END:VEVENT
BEGIN:VEVENT
UID:d
DTSTART:20261230T080000
RRULE:FREQ=DAILY;COUNT=3
SUMMARY:Trois jours
END:VEVENT
BEGIN:VEVENT
UID:e
DTSTART:20270101T100000
STATUS:CANCELLED
SUMMARY:Annulé
END:VEVENT
END:VCALENDAR'''.replace('\n','\r\n')
os.environ['TZ']='Europe/Paris'; __import__('time').tzset() if hasattr(__import__('time'),'tzset') else 0
l=X.agenda_lit(ics,J(2026,12,31),J(2027,1,7))
assert l==[(J(2026,12,31,8),True,'Trois jours'),(J(2027,1,1,8),True,'Trois jours'),(J(2027,1,2),False,'Anniversaire très long pour voir si la ligne pliée revient bien'),(J(2027,1,2),False,'Premier samedi'),(J(2027,1,5,14),True,'Réunion décalée')],l
assert X.ics_date('20260701T100000Z','')[0]==J(2026,7,1,12)
assert X.de_to(X.vers_to("L'été à Noël : ça brûle « où » … 20 °C ! 😀"))=="L'été à Noël : ça brûle \" où \" ... 20 degrés ! "
o=X.lignes('# Titre\n**gras** et `code` : '+'mot '*30+'\n* un point à 15 °C'); assert o[0]=='#Titre' and all(len(x.lstrip('#'))<=38 for x in o) and o[-1]=='- un point à 15 degrés',o
assert X.lignes('40 LET R=I*J*2 : 3 × 4\n**Note :** `fin`')==['40 LET R=I*J*2 : 3 x 4','Note : fin']; b=open((D+'/RESEAU/DESSIN.MAP'),'rb').read(); m=X.lit_map(X.sans_entete(b)); assert m and len(X.bmp(m))==192054; assert X.lit_map(b'Bonjour, ceci est un texte\r\n'*20) is None
open(T+'d.bmp','wb').write(X.bmp(m)); X.ecrit_pdf(T+'t.pdf','Poste 1, essai',"Essai (été) \\ Noël\n"+'\n'.join(f'Ligne {i} '+'0123456789'*8 for i in range(75))+'\fPage neuve'); X.ecrit_pdf(T+'i.pdf','image',plans=m); print('relais OK')

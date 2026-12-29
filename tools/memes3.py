"""Sheets 4 and 5: 128 memes with drawn scenes. Everyone in them is an adult and invented."""
from memes import *
from memes2 import card
import anime
CP='ChakraPetch-Bold.ttf'
def who(n): 
    sp=anime.CAST.get(n) or anime.X[n]; return anime.dress_up(sp,n)
def ch(c,n,mood,x,y,size,tilt=0,flip=False,head=False):               # character with the head centred at x,y
    w=int(size*S*1.9); top=int((y-size*.66)*S); k=size/128*S*.70; e=anime.render(who(n),mood,w,(int(size*1.5*S) if head else max(8,W-top)),k,w/2,size*.66*S,not head,1,tilt)
    if flip: e=e.transpose(Image.FLIP_LEFT_RIGHT)
    L=Image.new('RGBA',(W,W),(0,0,0,0)); L.paste(e,(int(x*S-w/2),top)); c.alpha_composite(L)
def wrap(d,t,f,w):
    o=[]
    for par in t.split('\n'):
        l=''
        for q in par.split(' '):
            if d.textlength((l+' '+q).strip(),font=f)>w*S and l: o.append(l); l=q
            else: l=(l+' '+q).strip()
        o.append(l)
    return o
def para(d,t,x,y,w,h,mx=14,fill='black',font=CP,mid=False,lh=1.13):
    s=mx
    while s>6.5:
        f=fnt(font,s); L=wrap(d,t,f,w)
        if len(L)*s*lh<=h and max(d.textlength(l,font=f) for l in L)<=w*S: break
        s-=.5
    y0=y+(h-len(L)*s*lh)/2 if mid else y
    for i,l in enumerate(L): d.text(((x+(w/2 if mid else 0))*S,(y0+i*s*lh)*S),l,font=f,fill=fill,anchor='ma' if mid else 'la')
def one(n,mood,top,bot,c0=(90,60,160),c1=(20,10,40),kind='v',x=64,y=74,size=84,ex=(),tilt=0,fr=0,mx=22):
    c=bg(c0,c1,kind); 
    for e in ex:
        if e[2]<0: put(c,e[0],e[1],-e[2],*e[3:])
    ch(c,n,mood,x,y,size,tilt)
    for e in ex:
        if e[2]>=0: put(c,*e)
    if fr: c=fry(c,fr)
    cap(c,top,3,mx); cap(c,bot,125,mx,'bot'); return c
def duo(a,am,b,bm,top,bot,c0=(90,60,160),c1=(20,10,40),kind='v',mx=20,size=64):
    c=bg(c0,c1,kind); ch(c,a,am,34,76,size,-.05); ch(c,b,bm,94,76,size,.05); cap(c,top,3,mx); cap(c,bot,125,mx,'bot'); return c
def vn(n,mood,name,text,c0=(255,170,200),c1=(120,120,220),opt=()):    # dating game screenshot
    c=bg(c0,c1); d=ImageDraw.Draw(c); [d.ellipse(((13+i*23)*S,(8+(i*37)%30)*S,(21+i*23)*S,(16+(i*37)%30)*S),fill=(255,255,255,90)) for i in range(5)]; ch(c,n,mood,64,46,82); d=ImageDraw.Draw(c)
    L=Image.new('RGBA',(W,W),(0,0,0,0)); q=ImageDraw.Draw(L); q.rounded_rectangle((4*S,82*S,124*S,124*S),5*S,fill=(24,14,48,232),outline=(255,120,180,255),width=S); q.rounded_rectangle((8*S,75*S,(18+len(name)*6.2)*S,87*S),4*S,fill=(255,70,140,255)); c.alpha_composite(L); d=ImageDraw.Draw(c); d.text((12*S,76*S),name,font=fnt(CP,9),fill='white')
    if opt:
        for i,o in enumerate(opt): d.rounded_rectangle((8*S,(90+i*11)*S,120*S,(99.5+i*11)*S),3*S,fill=(255,255,255) if i else (255,214,90)); para(d,o,11,89.6+i*11,106,10,9)
    else: para(d,text,9,89,110,33,12,'white')
    return c
def chat(title,ms):                                                   # group chat: (1 = me, text)
    c=Image.new('RGBA',(W,W),(236,232,246)); d=ImageDraw.Draw(c); d.rectangle((0,0,W,16*S),fill=(110,60,200)); para(d,title,5,1.5,118,13,10,'white'); n=len(ms); y=19; h=(107-3*n)/n
    for me,t in ms:
        f=fnt(CP,9); L=wrap(d,t,f,88); s=9
        while len(L)*s*1.12+4>h and s>6.5: s-=.5; f=fnt(CP,s); L=wrap(d,t,f,88)
        w=max(d.textlength(l,font=f) for l in L)/S+8; hh=len(L)*s*1.12+5; x=124-w if me else 4; d.rounded_rectangle((x*S,y*S,(x+w)*S,(y+hh)*S),4*S,fill=(90,190,255) if me else 'white'); [d.text(((x+4)*S,(y+2+i*s*1.12)*S),l,font=f,fill='white' if me else 'black') for i,l in enumerate(L)]; y+=hh+3
    return c
def review(n,mood,stars,name,t):
    c=Image.new('RGBA',(W,W),'white'); ch(c,n,mood,22,24,34,head=True); d=ImageDraw.Draw(c); d.rectangle((0,46*S,W,W),fill='white'); para(d,name,44,8,80,14,11); 
    for i in range(5): a=[(math.cos(-math.pi/2+k*math.pi/5)*(5.2 if k%2==0 else 2.2),math.sin(-math.pi/2+k*math.pi/5)*(5.2 if k%2==0 else 2.2)) for k in range(10)]; d.polygon([((50+i*13+p)*S,(32+q)*S) for p,q in a],fill=(255,180,20) if i<stars else (210,210,220))
    d.line((0,46*S,W,46*S),fill=(220,220,230),width=S); para(d,t,6,50,116,74,15); return c
def date(n,mood,name,bio,c0=(255,120,150),c1=(255,190,120)):          # dating profile
    c=bg(c0,c1); ch(c,n,mood,64,46,84); d=ImageDraw.Draw(c); g=Image.new('RGBA',(W,W),(0,0,0,0)); q=ImageDraw.Draw(g); [q.line((0,y,W,y),fill=(10,0,20,int(235*min(1,(y/S-62)/18)))) for y in range(62*S,W)]; c.alpha_composite(g); d=ImageDraw.Draw(c); d.text((6*S,68*S),name,font=fnt('Anton.ttf',15),fill='white',stroke_width=S//2,stroke_fill='black'); para(d,bio,6,87,116,38,11,'white'); return c
def news(n,mood,head_,sub,c0=(40,80,170),c1=(10,20,60)):
    c=bg(c0,c1); ch(c,n,mood,64,48,84); d=ImageDraw.Draw(c); d.rectangle((0,84*S,W,W),fill=(200,16,40)); d.rectangle((0,112*S,W,W),fill='white'); d.rectangle((3*S,77*S,44*S,87*S),fill='white'); d.text((6*S,77*S),'BREAKING',font=fnt(CP,8),fill=(200,16,40)); para(d,head_,5,88,118,23,13,'white','Anton.ttf'); para(d,sub,5,113.5,118,13,9.5); return c
def manga(n,mood,bub,sfx='',sm=''):                                   # black and white panel with speed lines
    y,x=np.mgrid[0:W,0:W]; a=np.arctan2(y-62*S,x-64*S); r=np.hypot(y-62*S,x-64*S)/S; rg=np.random.default_rng(len(bub)); w=rg.uniform(0,1,240); v=w[((a+math.pi)/(2*math.pi)*239.9).astype(int)]; m=np.where((v>.55)&(r>38+v*22),30,250); c=Image.fromarray(np.uint8(m)).convert('RGBA'); L=Image.new('RGBA',(W,W),(0,0,0,0)); ch(L,n,mood,64,80,78); g=L.convert('L'); q=np.asarray(g,float); q=np.where(q<70,15,np.where(q<140,120,np.where(q<200,205,252))); G=Image.fromarray(np.uint8(q)).convert('RGBA'); G.putalpha(L.getchannel('A')); c.alpha_composite(G); d=ImageDraw.Draw(c)
    d.ellipse((5*S,3*S,123*S,43*S),fill='white',outline='black',width=int(1.6*S)); d.polygon([(74*S,41*S),(70*S,54*S),(88*S,38*S)],fill='white'); d.line((74*S,41.6*S,70*S,54*S),fill='black',width=int(1.4*S)); d.line((70*S,54*S,88*S,38.6*S),fill='black',width=int(1.4*S)); para(d,bub,17,9,94,29,14,'black','Anton.ttf',True)
    if sfx: cap(c,sfx,125,24,'bot')
    d.rectangle((0,0,W-1,W-1),outline='black',width=2*S); return c
def react(items,head_=''):                                            # character left, line right
    c=Image.new('RGBA',(W,W),'white'); d=ImageDraw.Draw(c); y=0
    if head_: d.rectangle((0,0,W,22*S),fill='white'); para(d,head_,4,2,120,19,11); y=22
    n=len(items); h=(128-y)/n; cols=[(255,196,80),(120,220,255),(255,140,200),(170,255,150)]
    for i,(a,m,t) in enumerate(items):
        w=min(54,h*1.15); T=Image.new('RGBA',(W,W),(0,0,0,0)); ch(T,a,m,w/2,h*.52,min(h,54)*1.05); q=Image.new('RGBA',(int(w*S),int(h*S)),cols[i%4]); q.alpha_composite(T.crop((0,0,int(w*S),int(h*S)))); c.paste(q,(0,int((y+i*h)*S))); d=ImageDraw.Draw(c); para(d,t,w+4,y+i*h+2,122-w,h-4,14,mid=False if 0 else False); d.line((0,(y+(i+1)*h)*S,W,(y+(i+1)*h)*S),fill='black',width=S)
    return c
def quote(n,mood,t,by,c0=(20,20,30),c1=(60,50,80)):                    # wise words
    c=bg(c0,c1); ch(c,n,mood,100,82,58); d=ImageDraw.Draw(c); para(d,'"'+t+'"',6,8,72 if len(t)>8 else 100,88,14,'white'); para(d,'- '+by,6,102,66,22,9.5,(255,200,90)); return c
def warn(t,sub='',k=(255,200,30)):
    c=Image.new('RGBA',(W,W),k); d=ImageDraw.Draw(c); [d.polygon([((i*16)*S,0),((i*16+8)*S,0),((i*16-2)*S,12*S),((i*16-10)*S,12*S)],fill='black') or d.polygon([((i*16)*S,116*S),((i*16+8)*S,116*S),((i*16-2)*S,W),((i*16-10)*S,W)],fill='black') for i in range(10)]; para(d,t,7,16,114,72 if sub else 96,24,'black','Anton.ttf',True); 
    if sub: para(d,sub,7,90,114,24,11,'black',CP,True)
    return c
def ending(t,sub,n,mood,k=(150,10,40)):
    c=bg(k,(5,0,10)); ch(c,n,mood,64,66,78); d=ImageDraw.Draw(c); d.rectangle((0,0,W,20*S),fill=(0,0,0)); d.rectangle((0,94*S,W,W),fill=(0,0,0)); para(d,t,4,2,120,17,16,(255,60,90),'Anton.ttf',True); para(d,sub,5,96,118,30,11.5,'white',CP,True); return c
NV=(16,18,60); BK=(0,0,0)
C4=[
("HR Violation",vn('vivi','smug','VIVI','HR said I have to stop calling it "the crime van". it is a van. we do crimes in it.')),
("Grandma Lore",quote('grandma','smug','I have buried three husbands. Two of them were dead.','Grandma, 87')),
("Reply Hazy",chat('mom',[(0,'are you eating well'),(1,'define eating'),(0,'food'),(1,'define well')])),
("Red Flag",date('latency','crazy','LATENCY, 29','3 restraining orders (all mutual). I typed this yesterday. it arrives when you are vulnerable.')),
("Organ Economy",chat('BUYER 4',[(0,'is it still warm'),(1,'it is soup'),(0,'thats not what I asked'),(1,'its the only answer you get')])),
("Therapist Quit",one('vivi','laugh','MY THERAPIST','GOT A THERAPIST',(255,120,170),(90,20,90))),
("Live Laugh Lie",one('ceo','smug','LIVE LAUGH','LIE ON THE INVOICE',(120,60,190),(20,8,50))),
("Employee Month",news('crashout','laugh','EMPLOYEE OF THE MONTH FIRED INTO WALL','he did it himself, to be fair')),
("Gaslight",manga('vivi','smug','I DID NOT LIE. I DID A FANFIC OF THE TRUTH.')),
("Wage Slave",react([('guy','smile','day 1 at the new job'),('guy','crazy','day 2 at the new job')])),
("Feral Hour",one('raccoon','crazy','3 AM FERAL HOUR','THE BINS ARE OPEN',(30,40,80),BK,ex=[('🗑️',22,-100,34)])),
("Kill Count",chart("Grandma's kill count",[('wars',.3),('cooking',.55),('book club',1)],(230,30,80))),
("Lobotomy",one('bald','spiral','THEY SAID IT IS ALL IN MY HEAD','SO I HAD IT REMOVED',(120,190,210),(30,60,100),mx=17)),
("Villain Era",one('ginger','evil','NOT A PHASE','A TAX STRATEGY',(150,20,60),BK,'rays')),
("Bad Texter",chat('him (do not answer)',[(0,'u up?'),(1,'I am in the sewer'),(0,'hot'),(1,'it is actually'),(1,'something is boiling')])),
("Divorced Aura",one('beard','cry','DIVORCED AURA','VISIBLE FROM SPACE',(60,70,120),(10,10,30))),
("Cult Benefits",react([('ghost','smile','joining a cult'),('ghost','shock','the cult has mandatory fun fridays')])),
("No Survivors",review('nurse','laugh',5,'General Hospital-ish','went in with a cough. left with a different cough and somebody elses kidney. free parking.')),
("Noodle Shop 1 Star",review('ceo','disgust',1,'Grandmas Noodles','chef looked at me and said "you will die alone". correct but rude. broth 10/10.')),
("Priorities",one('kai','dead','CRIME IS FREE','PARKING IS 40 AN HOUR',(40,60,110),(10,10,30),mx=20)),
("Normal Human",news('robot','smile','LOCAL MAN "DEFINITELY NOT A ROBOT"','enjoys oxygen, small talk, 60 Hz')),
("Exorcism",post("exorcist: leave this body\nme: I also want to\nleave this body",[('👻',64,92,54)],c0=(80,50,120),h=46,sz=12)),
("Freak Match",vn('devil','love','???','you committed fraud? haha. me too. (moves closer)')),
("Dialogue Options",vn('grandma','angry','GRANDMA','',opt=('Apologise','Apologise louder','Run (she is faster)'))),
("Bad End 12",ending('BAD END 12','you were honest in a job interview','guy','dead')),
("Bad End 31",ending('BAD END 31','you asked her what is wrong. she TOLD you.','kai','shock')),
("True End",ending('TRUE END','you deleted the app. nothing happened. it was that easy.','kai','flat',(30,120,140))),
("Delulu",one('pink','love','DELULU IS','MY LEGAL DEFENCE',(255,150,200),(190,60,140),'rays')),
("The Voices",chart("voices in my head",[('mine',.08),('the pigeon',.5),('a sports commentator',1)],(255,140,40))),
("HR Meeting",manga('ceo','smug','WE ARE A FAMILY. THAT IS WHY NOBODY LEAVES.')),
("Freelance",react([('vivi','flat','be my own boss'),('vivi','angry','my boss is a psychopath')])),
("Hinge Prompt",date('crashout','shout','CRASHOUT, 39','typical sunday: SCREAMING. looking for: MY KEYS. forklift certified (they begged me to stop).')),
("Second Opinion",react([('nurse','flat','doctor: no more noodles'),('kai','think','me, choosing a new doctor')])),
("Pyramid",one('model','cool','IT IS NOT A PYRAMID','IT IS A HOT TRIANGLE',(255,210,90),(200,90,30),mx=19)),
("Funeral Plus One",chat('family group',[(0,'grandpa died'),(1,'can I bring a plus one'),(0,'its a funeral'),(1,'so is that a no'),(0,'...bring dessert')])),
("Tax Haunting",one('ghost','smile','I AM DEAD','AND THEY STILL WANT THE TAX FORM',(110,140,220),(20,20,70),mx=19)),
("Screaming Room",review('ginger','laugh',5,'Scream Room, 20/hour','screamed for an hour. the man in the next room screamed back. we are engaged.')),
("Knife Guy",manga('duck','evil','YOU BROUGHT BREAD TO A KNIFE FIGHT.','QUACK')),
("Moral Compass",one('fox','smug','MY MORAL COMPASS','POINTS AT SNACKS',(255,160,70),(120,40,20))),
("Situationship",news('blond','cry','SITUATIONSHIP DECLARED NATURAL DISASTER','relief funds: one iced coffee')),
("Landlord",ending('THE LANDLORD','raised the rent on the hole you fell into','villain','evil',(90,20,110))),
("Emotional Support",one('duck','smug','EMOTIONAL SUPPORT','DUCK (HE BITES)',(120,190,220),(30,60,90),mx=21)),
("Self Care",react([('pink','smile','self care'),('pink','evil','self care (arson)')])),
("Networking",vn('ceo','flat','CEO','lets connect. I have already connected. to your bank account.')),
("Healed",post("I am so healed that\nI only stalk my ex\nduring business hours",[('💅',64,92,60)],c0=(255,200,220),c1=(230,120,170),h=46,sz=12)),
("Ohio Court",news('bald','shock','JUDGE ASKS "WHAT THE HELL IS WRONG WITH YOU"','defendant: "where do I start"')),
("God Is Busy",chat('God',[(1,'hello??'),(0,'new phone who dis'),(1,'you MADE me'),(0,'gonna need you to narrow it down')])),
("Intrusive Thought",one('dog','crazy','INTRUSIVE THOUGHTS','HAVE A LOYALTY CARD',(230,150,60),(90,30,10),mx=19)),
("Unlicensed",warn('UNLICENSED DENTIST ON DUTY','he has pliers and a dream')),
("Do Not Lick",warn('PLEASE STOP LICKING THE REACTOR','it is getting confident',(255,130,40))),
("Days Since",warn('0 DAYS SINCE WE HAD TO TALK TO KEVIN','previous record: 0')),
("Office Fridge",warn('WHOEVER ATE MY LUNCH: IT WAS NOT LUNCH','call me. quickly.',(120,230,160))),
("Boyfriend Reveal",react([('ginger','laugh','my boyfriend is a lawyer'),('raccoon','cool','my boyfriend')])),
("Bank Call",chat('BANK',[(0,'did you spend 900 at SWORD HUT'),(1,'no'),(0,'sir we have video'),(1,'how do I look')])),
("Cat Therapist",vn('bcat','smug','DR. CAT','and how did it feel when he left? good. I knocked it off the table. next.')),
("Clown Resume",quote('clown','smug','My weakness is that I will be late. My strength is that you will miss me.','a job interview')),
("Astrology",one('dmoon','evil','MERCURY IS IN COURT','AGAIN',(50,30,110),BK,mx=20)),
("Unfollow",ending('SHE SAW IT','you liked a photo from 2017','blond','shock')),
("Mid Life",one('old','shout','I PEAKED IN 1987','AND I WILL PEAK AGAIN',(210,150,80),(90,40,30),mx=20)),
("Ate My Homework",manga('goat','cool','I ATE THE CONTRACT. LEGALLY WE NEVER MET.')),
("Free Trial",news('moon','smug','YOUR FREE TRIAL OF LIFE ENDS SOON','cancel any time (you cannot)')),
("Wellness App",chart('your day by wellness app',[('calm',.03),('screaming',.7),('buffering',1)],(60,190,160))),
("Vegan Vampire",date('dmoon','smug','NYX, 412','vampire but vegan. bites tomatoes in the dark. looking for someone with low expectations and iron.')),
("Group Project",react([('hacker','cry','did all the work'),('devil','laugh','"we" did great')],'group project')),
]
C5=[
("Miku Alibi",card('court notes','judge: where were you on the night of the crime\nme: Miku concert\njudge: ...front row?\nme: front row\njudge: case dismissed',(0,170,170))),
("Teto Drill",card('dentist','patient asked for "the Teto". I have two drills now. business has never been better.',(220,40,80))),
("Leek Crime",card('police scanner','suspect armed with a leek. suspect is spinning it. officers are clapping along.',(0,170,170))),
("Miku HR",card('hr desk','employee replaced all alarms with a 240 BPM song. productivity up 300%. two people levitated.',(0,170,170))),
("Teto Loan",card('bank of bread','loan denied. reason given: "you wrote TETO in every field". it was Tuesday. I had no choice.',(220,40,80))),
("Luka Tuna",card('fish market','a pink-haired woman bought all the tuna and stared at me for 4 minutes. best day of my career.',(230,110,170))),
("Rin Roller",card('roadworks','WHO GAVE THE BLOND TWINS A ROAD ROLLER. WHO KEEPS GIVING THEM THE ROAD ROLLER.',(240,190,30))),
("Kaito Ice",card('ice cream truck','blue scarf guy bought the truck. not the ice cream. the truck. he lives there now.',(50,90,220))),
("Gumi Carrot",card('veg conspiracy','leek. carrot. baguette. they are building something. I have a board with red string.',(110,200,60))),
("Synth Funeral",card('last will','at my funeral play the 3000 BPM one. I want the priest to lose his footing.',(0,170,170))),
("Miku Rent",card('landlord cope','tenant paid rent in Miku figures. I accepted. I am not proud. I have never been happier.',(0,170,170))),
("Teto Bless",card('grandma.exe','this Teto girl. nice posture. good lungs. good bread. why can you not bring home a Teto, Kai.',(220,40,80))),
("Moth Riot",one('moth','crazy','LIGHTS OFF?','RIOT.',(255,150,60),(70,10,40),'rays')),
("Moth Contract",vn('moth','smile','MOTH-8','my label owns my voice, my face and one (1) antenna. anyway buy the lamp.',(255,190,120),(200,80,140))),
("Moth Fanbase",chart('MOTH-8 fanbase',[('moths',.4),('lamp salesmen',.7),('people who are Fine',1)],(255,170,60))),
("Meet And Greet",react([('moth','laugh','meet and greet'),('moth','evil','meat and greet')])),
("Protagonist",one('student','cool','DEAD PARENTS','PLOT ARMOR UNLOCKED',(90,130,230),(20,20,70),mx=20)),
("Power Of",manga('kai','angry','THE POWER OF FRIENDSHIP? I HAVE A GUN PERMIT.','')),
("Beach Trauma",react([('blond','laugh','beach episode'),('blond','cry','someone mentions her brother')])),
("Six Hour Glance",post("anime rivals after\nlooking at each other\nonce in episode 2",[('😳',36,92,50),('🥵',92,92,50)],c0=(255,190,200),c1=(200,90,140),h=46,sz=12)),
("Yandere Kitchen",one('pink','crazy','DINNER IS READY','YOU ARE LATE. HE IS DINNER.',(120,10,40),BK,ex=[('🔪',100,94,40,15)],mx=18)),
("Tsundere Bill",manga('ginger','disgust','I-IT IS NOT LIKE I PAID YOUR BAIL FOR YOU, IDIOT.')),
("Isekai Forms",vn('nurse','smile','GODDESS','you died! truck. classic. please fill in form 7B. the hero slots are full. we have: toll booth.')),
("Isekai Again",ending('REBORN','as the truck','guy','shock',(40,110,180))),
("Hot Spring",news('beard','shout','HOT SPRING EPISODE INTERRUPTED BY PLOT','nobody can find the bucket')),
("Mentor Dies",quote('old','smile','I will tell you everything after this battle.','mentor, minutes to live')),
("Mecha Pilot",one('blond','dead','I PILOT A GOD MACHINE','I CANNOT OPEN A JAR',(150,160,200),(50,50,90),mx=19)),
("Demon King",date('villain','smug','DEMON KING, 900','has a castle. has a tragic past. cooks. your mother likes him. RUN or do not.')),
("Sword Name",react([('kai','cool','names his sword'),('kai','cry','sword does not text back')])),
("Tournament Lore",manga('monkey','shout','MY POWER LEVEL IS A MEDICAL CONDITION!')),
("Cat Girl Tax",chat('CATGIRL (landlady)',[(0,'rent is due nya'),(1,'its the 3rd'),(0,'nya means I have a lawyer')])),
("Kuudere",one('latency','flat','SHE FEELS NOTHING','(she feels it on thursday)',(120,190,255),(40,50,130),mx=20)),
("Anime Hospital",review('student','cry',4,'Anime Hospital','fell from a building. they gave me one bandage on my cheek. I am 100% healed.')),
("Childhood Friend",ending('CHILDHOOD FRIEND','has never won. will never win. brought snacks anyway.','ginger','cry',(230,110,60))),
("Exposition",vn('hacker','smug','NERD','as you know, my brother, whom you also know, we are brothers. let me explain the war.')),
("Ninja Tax",one('bcat','cool','NINJA RUN','CALORIES: 9. DIGNITY: 0.',(60,60,110),BK,mx=20)),
("Budget Cut",react([('kai','smug','episode 1'),('bald','spiral','episode 9')])),
("Death Flag",chat('SOLDIER BOY',[(0,'after this war I will marry her'),(1,'DELETE THAT'),(0,'I also bought a boat'),(1,'BRO')])),
("Final Boss Rent",one('algo','smug','FINAL BOSS','SPLITS RENT WITH 3 GOBLINS',(130,10,40),BK,mx=20)),
("Ping 2000",one('latency','spiral','HIT ME ON MONDAY','FELT IT ON WEDNESDAY',(70,150,240),(20,20,90),'rays',mx=20)),
("Lag Lawyer",quote('latency','smug','I did not lose. The loss has not arrived yet.','Lady Latency')),
("Packet Loss",chat('LATENCY',[(0,'I lo'),(0,'I love'),(0,'packet lost'),(1,'you what???'),(0,'...you what what')])),
("Forklift Love",vn('crashout','cry','CRASHOUT','my ex-wife got the house. I GOT THE FORKLIFT. WHO WON, KAREN. WHO WON.',(255,170,90),(140,50,40))),
("Gutter Mix",review('dj','laugh',5,'DJ Gutterline live','he played a car alarm for 40 minutes. a man proposed. the car was his.')),
("Layoffs",news('ceo','flat','CEO REPLACES ENTIRE TEAM WITH ONE CHAIR','the chair has asked for a raise')),
("Algo Knows",vn('algo','smug','ALGORITHM','you paused on that post for 0.4 seconds. here are 900 more. here is your ex. here is a coffin sale.',(170,20,60),(30,0,30))),
("Screen Time",quote('algo','crazy','You are not addicted. You are LOYAL.','The Algorithm')),
("Touch Grass Ad",warn('GRASS: NOW WITH ADS','premium grass 9.99 a month',(130,220,110))),
("Pigeon Union",news('pigeon','cool','PIGEON ELECTED MAYOR. AGAIN.','platform: bread. policy: bread.')),
("Pigeon Wisdom",quote('pigeon','dead','coo.','pigeon (translation: we all die in a car park)')),
("Pigeon Date",date('pigeon','smug','PIGEON, ??','6 ft 1 (stacked). owns a coat. has seen your search history from the window. coo.')),
("Vivi Morning",react([('vivi','dead','before coffee'),('vivi','crazy','after coffee')])),
("Vivi Honest",chat('vivi',[(1,'did you hide the body'),(0,'what body'),(1,'good'),(0,'no seriously WHICH body')])),
("Vivi Rating",review('vivi','flat',2,'Being An Adult','too long. bad side quests. sound design ok. would not pre-order again.')),
("Grandma Ammo",one('grandma','laugh','SHE KNITS','BODY ARMOR',(150,80,170),(50,10,70),ex=[('🧶',24,100,34)])),
("Grandma Threat",chat('GRANDMA',[(0,'Kai. eat something.'),(1,'im fine'),(0,'I have killed for less'),(1,'im eating im eating')])),
("Grandma Date",date('grandma','cool','GRANDMA, 87','widow (x3, unrelated). owns a shotgun and a van. no time wasters, I have about nine good years.')),
("Double Text",post("texting \"lol\" from the\nbottom of a well",[('😐',64,92,60)],c0=(30,40,60),c1=(5,5,15),h=36,sz=14)),
("Bug Not Feature",warn('THIS IS NOT A BUG. HE WORKS HERE.','',(255,120,180))),
("Two Wolves",duo('dog','angry','dog','cry','TWO WOLVES INSIDE YOU','BOTH ARE UNEMPLOYED',(90,110,150),(20,20,50))),
("Clown To Clown",duo('clown','smug','clown','cry','CLOWN TO CLOWN','COMMUNICATION',(255,210,90),(230,70,90),'rays')),
("Good Cop",duo('cop','smile','duck','evil','GOOD COP','DUCK',(60,90,180),(10,20,60))),
("Couple Goals",duo('devil','love','ghost','love','MET AT A FUNERAL','(HIS)',(200,60,120),(40,0,50))),
("End Credits",one('kai','smile','YOU SCROLLED','THIS FAR. GO TO BED.',(60,200,220),(30,20,90),'rays')),
]
MM4=[p for _,p in C4]; N4=[n for n,_ in C4]; MM5=[p for _,p in C5]; N5=[n for n,_ in C5]
print(len(MM4),len(MM5)); assert len(MM4)<=64 and len(MM5)<=64
def sheets():
    r=[]
    for m in (MM4,MM5):
        c=Image.new('RGB',(1024,1024),(20,10,30))
        for i,x in enumerate(m): c.paste(x.convert('RGB').resize((128,128),Image.LANCZOS),((i%8)*128,(i//8)*128))
        r.append(c)
    return r
if __name__=='__main__':
    a,b=sheets(); a.save('/tmp/m4.png'); b.save('/tmp/m5.png')

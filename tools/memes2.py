"""Sheets 2 and 3: 2026 memes, cursed ones, singer-software fandom, anime tropes. Emoji art (OFL) plus own drawings and text."""
from memes import *
import math
def card(who,txt,k=(29,155,240),likes='67K',dark=True):               # a text post, no picture
    bgc,fg=((14,14,22),(240,240,250)) if dark else ((255,255,255),(10,10,20)); c=Image.new('RGBA',(W,W),bgc); d=ImageDraw.Draw(c)
    d.ellipse((5*S,5*S,25*S,25*S),fill=k); d.text((15*S,15*S),who[0].upper(),font=fnt('Anton.ttf',12),fill='white',anchor='mm')
    d.text((29*S,5*S),who,font=fnt('ChakraPetch-Bold.ttf',9),fill=fg); d.text((29*S,15*S),'@'+who.lower().replace(' ','')[:14],font=fnt('ChakraPetch-Bold.ttf',7.5),fill=(130,130,150))
    s=16
    def wrap(s):
        o=[]; f=fnt('ChakraPetch-Bold.ttf',s)
        for par in txt.split('\n'):
            l=''
            for w in par.split(' '):
                if d.textlength((l+' '+w).strip(),font=f)>118*S: o.append(l); l=w
                else: l=(l+' '+w).strip()
            o.append(l)
        return o
    while len(wrap(s))*s*1.14>82 or max(d.textlength(l,font=fnt('ChakraPetch-Bold.ttf',s)) for l in wrap(s))>119*S: s-=.5
    for i,l in enumerate(wrap(s)): d.text((5*S,(30+i*s*1.14)*S),l,font=fnt('ChakraPetch-Bold.ttf',s),fill=fg)
    d.text((5*S,116*S),f'♥'.replace('♥','<3')+f' {likes}   reply   repost',font=fnt('ChakraPetch-Bold.ttf',8),fill=(255,80,140)); return c
def moth(c,x,y,h,mood=0,arms=0):                                      # MOTH-8, the game's own virtual idol
    d=ImageDraw.Draw(c); u=h*S/100; X,Y=x*S,y*S
    P=lambda p,f: d.polygon([(X+a*u,Y+b*u) for a,b in p],fill=f)
    E=lambda a,b,r,q,f: d.ellipse((X+(a-r)*u,Y+(b-q)*u,X+(a+r)*u,Y+(b+q)*u),fill=f)
    for s in(-1,1):
        P([(s*8,18),(s*58,-10),(s*62,26),(s*40,34),(s*52,52),(s*10,44)],(196,170,120)); E(s*44,8,9,9,(90,50,70)); E(s*44,8,4,4,(255,210,90))
        d.line([(X+s*8*u,Y-44*u),(X+s*20*u,Y-64*u),(X+s*36*u,Y-70*u)],fill=(240,225,190),width=int(3*u))
        for k in range(5): d.line([(X+s*(14+5*k)*u,Y-(56+3.2*k)*u),(X+s*(12+6*k)*u,Y-(68+2*k)*u)],fill=(240,225,190),width=int(2*u))
    P([(-16,22),(16,22),(26,62),(-26,62)],(70,50,96)); P([(-26,56),(26,56),(28,62),(-28,62)],(255,210,90))
    for a in range(-24,25,6): E(a,20+abs(a)*-.12,8,8,(250,240,215))
    E(0,-16,31,31,(120,96,140)); E(0,-10,24,24,(250,226,208)); P([(-26,-18),(-20,-38),(20,-38),(26,-18),(14,-24),(8,-14),(0,-25),(-8,-14),(-14,-24)],(120,96,140))
    for s in(-1,1):
        if mood==1: d.arc((X+(s*11-6)*u,Y-10*u,X+(s*11+6)*u,Y+2*u),180,360,fill=(60,30,60),width=int(2.4*u))
        else: E(s*11,-6,6,8 if mood!=2 else 10,(50,24,60)); E(s*11+1.6,-9,2.2,2.6,(255,240,180))
    if mood==2: E(0,7,5,6,(150,40,60))
    else: d.arc((X-5*u,Y+1*u,X+5*u,Y+8*u),10,170,fill=(150,40,60),width=int(2*u))
def idol(top,bot,mood=0,c0=(80,50,120),c1=(20,10,40),kind='v',ex=[],h=74,x=64,y=72,fr=0):
    c=bg(c0,c1,kind); moth(c,x,y,h,mood)
    for e in ex: put(c,*e)
    if fr: c=fry(c,fr)
    cap(c,top,3,22); cap(c,bot,125,22,'bot'); return c
def lamp(c0=(20,14,30),c1=(90,60,20)): return bg(c0,c1,'r')
NV=(16,18,60); BK=(0,0,0)
A=[ # (title, picture) ---- 2026
("Raccoon Loaf",pic([('🦝',64,74,92)],'SHAPE: LOAF','thriving regardless',(150,190,160),(50,80,70))),
("Hold On Little Guy",pic([('🐒',50,72,66),('🧸',92,84,50)],'ME AND MY ONE','EMOTIONAL SUPPORT BOLT',(170,210,180),(60,100,80),mx=19)),
("Cortisol Spike",chart("cortisol levels",[("bear attack",.2),("tax letter",.45),("unknown number calls",1)],(255,40,40))),
("Cortisol Low",pic([('🕺',64,70,82)],'CORTISOL:','0.000',(120,255,190),(20,110,120),'rays')),
("Kinda Chic",post("being 400 credits in debt\nand full of noodles\nis kinda chic",[('💅',38,90,50),('🍜',92,90,52)],(250,220,235),(230,150,190),h=46,sz=12)),
("Things To Say",post("things to say to a cop:\n- skill issue\n- your siren is off key\n- race me",[('🚓',64,100,50)],h=60,sz=11,c0=(40,60,140))),
("Slow Clap",pic([('🐈‍⬛',64,74,84),('👏',26,92,34),('👏',102,92,34)],'WOW.','incredible decision',(230,230,230),(150,150,160))),
("Pointing",pic([('🫵',44,70,62),('🤖',98,72,48)],'THIS ONE.','THIS ONE RIGHT HERE',(255,170,80),(200,50,60))),
("Walks Away",pic([('🐧',64,86,38),('⛰️',100,58,60)],'HE HAS SEEN','THE PATCH NOTES',(230,240,255),(150,180,215))),
("Meme Reset",post("great meme reset of 2026\nday 1: 2016 is back\nday 2: we regret it",[('📼',40,92,46),('🐸',92,92,46)],(255,130,190),(120,60,220),h=46,sz=11.5)),
("Shield Guy",pic([('💀',48,66,64),('🛡️',92,80,56)],'BONK BONK','BONK BONK BONK',(90,90,110),(20,20,30),fr=.7)),
("Slop",pic([('🪣',64,76,78),('🤖',64,48,40)],'FRESH','SLOPAGANDA',(120,150,70),(40,50,20))),
("Mogged",pic([('🗿',42,64,80),('🚶',104,92,34)],'MOGGED BY','A STATUE',(230,200,160),(120,80,60))),
("Maxxing",rows([('🍜','noodlemaxxing'),('😴','sleepmaxxing\n(crashed)'),('💸','debtmaxxing')])),
("Token Maxxing",chart("what I am maxxing",[("health",.02),("savings",.01),("drift angle",1)],(255,180,0))),
("Just Born",post("grandma.exe: hi! you said\nyou were just born.\ncongrats on arriving!",[('👶',44,92,48),('🖥️',90,92,46)],h=46,sz=11.5,c0=(120,190,255))),
("Why Would I",pic([('🦊',64,70,82)],'WHY WOULD I','DECEIVE YOU',(255,190,120),(140,60,20))),
("He Ignores It",pic([('😐',44,74,56),('🔥',94,56,44),('🔥',104,92,44),('🔥',74,102,34)],'TRYNA IGNORE','THE CHECK ENGINE LIGHT',(110,70,60),(200,70,10),mx=19)),
("Canon Event",pic([('🍂',30,48,34),('🍂',100,60,30),('🧎',64,82,58)],'OCTOBER','CANON EVENT',(210,120,50),(90,40,20))),
("Fruit Drama",post("fruit love island S4:\nthe banana LEFT",[('🍌',26,90,44),('🍓',64,90,38),('🍍',102,86,48)],(255,190,150),(255,90,140),h=32)),
("Everything Good",post("hot noodles. dry socks.\nboss missed his slam.\nhallelujah",[('🙌',64,90,58)],(255,230,150),(240,160,90),h=46,sz=12)),
("Director",pic([('🧑‍✈️',64,60,60),('📺',28,96,36),('📺',100,96,36)],'CUE THE','TRUCK IN HIS LANE',(30,60,80),BK)),
("Out Partying",post("they are all out partying.\nmeanwhile me, 3 AM,\nupgrading a gearbox:",[('🔧',44,92,48),('🧔',90,90,50)],h=46,sz=11.5,c0=NV)),
("Moo",pic([('🐄',64,70,86)],'MOO','VIRUS DETECTED',(120,230,120),(40,120,60),fr=.5)),
("Jupiter Tape",pic([('🪐',64,66,86)],'2011','what did they hear',(10,10,20),(50,30,30),fr=.3)),
("Coat Thought",post("what haunted me as\nI put on my helmet:",[('🏖️',64,86,76)],(255,220,140),(255,150,110),h=34)),
("20 Years Old",pic([('🧀',64,70,78)],'HE IS','20 YEARS OLD',(255,240,190),(200,150,60))),
("Not Over",post("the finale was fake.\nthe real ending drops\nTuesday. trust.",[('📌',36,90,44),('🧵',90,90,48)],h=46,sz=12,c0=(170,40,40))),
("Sax Gets Louder",pic([('🎷',64,66,86)],'SAX GETS LOUDER','when I see the bill',(20,20,70),BK)),
("Speedrun",post("any% speedrun:\nget kicked out of\nthe corp lobby",[('🏃',36,90,48),('🏢',92,88,58)],h=46,sz=12.5,c0=(0,120,120))),
("Beggars",pic([('👑',64,42,40),('🧔',64,80,58)],'SOMEBODY REMOVE','THESE TOLL BOOTHS',(130,100,60),(40,30,20),mx=19)),
("Raccoon Union",pack('RACCOON UNION',['🦝','🦝','🦝','🗑️','📜','🥪'])),
# ---- cursed
("Beans",pic([('🫘',64,68,90)],'BEANS','are inside the engine',(120,40,30),(40,10,10),fr=.5)),
("The Horse",pic([('🐴',64,70,90)],'THE HORSE','IS IN THE WALLS',(20,20,20),(60,50,50),fr=.8,fl=[(50,56),(78,56)])),
("Do Not Look",pic([('👁️',64,62,70),('🪟',64,62,110)],'DO NOT LOOK UP','he hates that',(10,14,30),BK,fr=.3)),
("Milk Man",pic([('🥛',64,70,80)],'THE MILK','REMEMBERS',(200,210,230),(60,70,90))),
("Tooth",pic([('🦷',64,70,84)],'FOUND THIS','IN THE NOODLES',(180,60,60),(50,10,20))),
("Many Hands",pic([(('🖐️'),20+22*i,60+18*(i%2),36) for i in range(5)],'HANDS','more hands',(40,0,40),BK,fr=.4)),
("Clown At 3",pic([('🤡',64,78,70),('🚪',104,70,60)],'3:33 AM','DOORDASH IS HERE',(14,14,34),(60,0,0),fr=.4)),
("Bones",post("fun fact: there is a\nskeleton inside you\nand it is WET",[('🦴',36,90,46),('💦',92,90,46)],h=46,sz=12.5,c0=(120,20,50))),
("Worm",pic([('🪱',64,70,84)],'HE RUNS','THE COMPANY NOW',(150,110,80),(60,40,30))),
("Void Cat",pic([('🕳️',64,86,80),('🐈‍⬛',64,54,52)],'CAME FROM','THE HOLE. PAYS RENT.',(80,60,120),(20,10,40),mx=20)),
("Fine Print",post("terms and conditions:\n47. we get the knees",[('🦵',44,88,54),('🦵',90,88,54)],h=34,c0=(230,230,220),c1=(150,150,140))),
("Grave Wifi",pic([('🪦',64,76,74),('📶',64,44,34)],'EVEN HERE','2 BARS',(40,60,50),(10,20,16))),
("Dead Inside",rows([('😀','outside'),('💀','inside'),('📎','also inside\n(accident)')])),
("Mannequin",pic([('🧍',24,78,54),('🧍',64,78,54),('🧍',104,78,54)],'ONE OF THEM','BLINKED',(170,170,160),(60,60,60),fr=.4)),
("Elevator",pic([('🛗',64,70,86)],'FLOOR -7','YOUR EX IS HERE',(60,60,70),(140,0,0),mx=22)),
("Egg",pic([('🥚',64,72,76)],'IT IS WARM.','IT IS TALKING.',(250,230,190),(160,120,70))),
("Spoon",pic([('🥄',64,70,84)],'HE KNOWS','WHAT YOU ATE',(70,80,110),(10,10,20))),
("Funeral Lag",post("grandpa's last words:\n'your ping is awful'",[('👻',44,88,52),('📡',92,88,46)],h=34,c0=(60,60,90))),
("Meat",pic([('🥩',64,72,82)],'YOU ARE','PILOTING THIS',(140,20,40),(40,0,10),fr=.4)),
("Baby Shark Tax",pic([('🦈',64,72,88)],'PAID HIS TAXES','WITH LEGS',(40,120,200),(0,30,80),mx=22)),
("Cursed Recipe",rows([('🥛','cereal'),('🍜','cereal, hot'),('🔋','cereal, 12V')])),
("Do Not Resist",pic([('🦆',26,78,42),('🦆',64,70,52),('🦆',102,78,42)],'THE COUNCIL','VOTED. RUN.',(50,70,40),(10,20,10))),
("Clown Car",pic([('🚗',64,80,72),('🤡',44,52,30),('🤡',66,46,30),('🤡',88,54,30)],'CARPOOL','(they were in there already)',(255,210,90),(230,90,60))),
("Moon Teeth",pic([('🌚',64,68,92)],'IT GREW TEETH','AGAIN',(5,5,20),(40,10,50),fr=.5)),
("Lost Dog",post("LOST DOG\nhas knees. do NOT\nmake eye contact",[('🐕‍🦺',64,90,64)],(250,250,240),(200,200,180),h=46,sz=12.5)),
("Error Human",pic([('🧑‍🦲',64,68,82)],'HUMAN.EXE','HAS STOPPED BLINKING',(0,60,200),(0,30,120),mx=20)),
("Organ Trail",pack('SIDE HUSTLE KIT',['🫀','🧊','🚲','🌃','📦','🤐'])),
("Tax Goose",pic([('🪿',64,72,88)],'HE HAS','YOUR ADDRESS',(200,230,250),(110,140,170))),
("Sleep",chart("hours slept",[("doctor says",1),("me",.22),("the thing in the vents",.6)],(90,60,200))),
("Mirror",pic([('🪞',64,70,90),('🙂',64,60,36)],'IT SMILED','FIRST',(30,30,40),BK,fr=.3)),
]
B=[ # ---- singer software fandom: words only, plus MOTH-8
("Custody Battle",card('football mum','World Cup update: my country lost, so Miku lives with the neighbours now. Every second weekend.',(0,170,170))),
("Miku Monday",card('desk goblin','Boss: we have a deadline.\nMe: it is Miku Monday.\nBoss: ...my apologies.',(0,170,170))),
("Teto Tuesday",card('bread cultist','Teto Tuesday is a religious holiday and HR will be hearing from my priest.',(220,40,80))),
("April Fools",card('lore dump','Teto went from April Fools joke to stadium shows. I went from gifted kid to this parking lot.',(220,40,80))),
("31 Chimera",card('wiki brain','Teto is officially 31. She has a career. I have 41 unread letters from my bank.',(220,40,80))),
("Not A Vocaloid",card('actually guy','ACTUALLY Teto is not a Voc-\n*gets hit by a baguette at 180 km/h*',(220,40,80))),
("Leek Budget",card('finance bro','Rent: 0\nFood: 0\nMiku figures: 4,200\nsomeone help me balance this',(0,170,170))),
("Hologram",card('front row','cried at a projector today. the projector was Miku. I would do it again.',(0,170,170))),
("The Duet",card('duet truther','Miku AND Teto in one song?? my cortisol is at 0. my wallet is at 0.',(120,90,220))),
("Vocal Range",card('producer P','human singer: can you lower the key?\nMiku: 240 BPM, no breathing, let us go',(0,170,170))),
("Tuning Hell",card('producer P','spent 9 hours tuning one Teto vowel. she now sounds like a haunted fridge. shipping it.',(220,40,80))),
("Neru Mood",card('phone yellow','Neru texting angrily is the most accurate drawing of me ever made',(240,190,30))),
("Figure Shelf",card('shelf physics','the shelf holding 34 Mikus has collapsed. no survivors. 34 more ordered.',(0,170,170))),
("Teto Territory",card('sign maker','WARNING:\nyou are entering Teto territory. surrender your bread.',(220,40,80))),
("Therapist",card('therapy log','therapist: and what do we do when we are sad?\nme: Miku concert\ntherapist: no\ntherapist: ...when',(0,170,170))),
("Pear?",card('pearshaped','is it a synth? is it a chimera? is it Tuesday? then it is Teto.',(220,40,80))),
("MOTH-8 Debut",idol('MOTH-8','SINGS ONLY ABOUT LAMPS',1,ex=[('💡',104,48,34)])),
("Lamp Tour",idol('SOLD OUT','(300 lamps attended)',1,(255,180,60),(120,40,20),'rays')),
("LAMP",idol('LAMP','L A M P',2,(255,230,140),(200,120,20),'r',[('💡',26,56,40),('💡',104,56,40)],h=64,fr=.5)),
("Her Range",idol('VOCAL RANGE:','40 TO 60 WATTS',0,(40,60,110),(10,10,30))),
("Ex Lamp",idol('HER EX','WAS AN LED',2,(120,130,150),(30,30,50))),
("Moth Fan",post("me explaining MOTH-8\nlore at a funeral:",[('🧑‍🏫',38,90,52),('🪦',94,90,48)],h=34,c0=(70,90,80))),
("Moth Diet",idol('ATE MY SWEATER','then dropped an album',1,(200,120,160),(70,20,60))),
("Encore",idol('ENCORE','(ate the stage)',2,(20,90,120),(0,10,30),'rays')),
# ---- anime tropes
("Window Seat",pic([('🪟',92,56,58),('🧑‍🎓',44,78,60)],'WINDOW SEAT,','LAST ROW. HE IS HIM.',(140,200,255),(230,190,210),mx=20)),
("One Percent",pic([('😈',64,70,84)],'THIS WAS ONLY','1% OF MY POWER',(60,0,80),BK,fr=.4)),
("Five Minutes",post("'5 minutes until it\nexplodes'\n*9 episodes later*",[('💣',44,92,46),('🕰️',92,92,46)],h=46,sz=12.5,c0=(140,60,30))),
("Truck",pic([('🚚',64,74,92)],'CONGRATS ON YOUR','NEW FANTASY LIFE',(120,190,240),(240,200,160),mx=20)),
("Beach Episode",pic([('🏖️',64,66,80)],'THE WAR IS PAUSED','BEACH EPISODE',(120,220,255),(255,220,150),mx=20)),
("Filler",pic([('🍠',64,72,72)],'34 EPISODES','ABOUT THIS POTATO',(190,220,140),(100,130,60))),
("Toast",pic([('🏃‍♀️',50,78,62),('🍞',94,52,36)],'LATE LATE LATE','*drifts into love interest*',(255,190,210),(255,120,160),mx=21)),
("Friendship",chart("damage by source",[("sword",.12),("magic",.2),("friendship speech",1)],(255,90,180))),
("Flashback",pic([('👦',64,72,76)],'MID PUNCH?','FLASHBACK (40 MIN)',(200,180,130),(120,100,70))),
("Get In The Robot",post("get in the robot.\n'no'\nget in the car.\n'ok'",[('🚗',92,96,48),('🧍',38,94,48)],h=60,sz=12,c0=(90,40,150))),
("Congrats",pic([('👏',20,60,30),('👏',50,48,30),('👏',80,48,30),('👏',108,60,30),('🧍‍♂️',64,86,48)],'CONGRATULATIONS!','(nobody understood it)',(180,220,250),(240,240,220),mx=19)),
("Unfamiliar Ceiling",pic([('💡',64,60,44)],'AN UNFAMILIAR','PARKING LOT',(210,210,200),(130,130,120))),
("Glasses Push",pic([('🤓',64,72,82)],'*PUSHES GLASSES*','just as I calculated',(200,220,255),(90,110,190),mx=21)),
("Villain Talk",post("villain: before I kill you\nlet me explain my\nchildhood, act 1 of 7",[('🦹',44,92,50),('🍿',92,92,46)],h=46,sz=11.5,c0=(80,0,50))),
("Falls 900m",pic([('🧗',90,48,34),('🩹',44,84,56)],'FELL 900 M','LANDED IN A BUSH. FINE.',(130,200,150),(60,100,80),mx=20)),
("Domain",pic([('🍜',64,74,66),('🌀',64,66,108)],'DOMAIN EXPANSION','ALL YOU CAN EAT',(60,0,20),BK,mx=20)),
("Sub Or Dub",rows([('🗣️','sub'),('🔊','dub'),('🐐','goat noises')])),
("Hair Color",pic([('👩‍🦰',26,74,42),('🧑‍🦳',64,74,42),('👱',102,74,42)],'PINK HAIR =','PLOT ARMOR',(255,170,220),(170,80,200))),
("Tournament",pic([('🏆',64,72,76)],'WORLD IN DANGER?','TOURNAMENT ARC',(255,210,80),(170,80,10),'rays',mx=20)),
("Season Two",post("season 2:\nannounced 2019.\nI have grandchildren now",[('👴',64,90,58)],h=46,sz=12,c0=(120,120,150))),
("Animation Budget",rows([('🎆','episode 1'),('🙂','episode 6'),('🥔','episode 11')])),
("Hand Signs",pic([('🤞',24,72,40),('🤘',64,72,40),('🫰',102,72,40)],'47 HAND SIGNS','to open a door',(40,70,140),(10,10,50),mx=22)),
("Nani",pic([('😳',64,70,84)],'NANI','?!?!',(255,80,60),(120,0,40),'rays',.4)),
("Senpai",pic([('👀',64,68,80)],'SENPAI NOTICED','THE BODYWORK DAMAGE',(255,190,220),(230,100,160),mx=19)),
("Crow Student",pic([('🐦‍⬛',64,72,80)],'TRANSFER STUDENT','has seen the finale',(90,100,140),(20,20,50),mx=20)),
("Training Arc",rows([('🥲','before'),('🏋️','3 min montage'),('⚔️','kills god')])),
("Power Level",pic([('🌡️',64,70,76)],'YOUR LEVEL IS','A ROOM TEMPERATURE',(120,255,180),(20,100,70),mx=20)),
("Isekai Slime",pic([('🪨',64,74,78)],'REBORN AS A ROCK','STILL HAS A HAREM',(150,160,170),(70,80,90),mx=19)),
("Opening Skip",pic([('⏭️',64,70,74)],'YOU SKIPPED THE','OPENING? BLOCKED.',(255,60,90),(80,0,60),mx=20)),
("Waifu Tax",card('ledger','spent my rent on gacha. got a 3-star spoon. the spoon has a sad backstory. worth it.',(255,120,60))),
("Body Swap",pic([('🐕',36,74,54),('🔁',64,48,28),('👨‍💼',94,74,54)],'BODY SWAP EPISODE','productivity +40%',(160,210,255),(200,150,240),mx=19)),
("Crossover",post("anime where nothing\nhappens for 12 episodes\n10/10 I wept",[('🍵',44,92,46),('😭',92,92,48)],h=46,sz=11.5,c0=(130,190,140))),
("Final Form",pic([('🦐',64,70,86)],'THIS IS NOT EVEN','MY FINAL SHRIMP',(255,140,100),(120,20,60),'rays',mx=20)),
("To Be Continued",pic([('⬅️',40,96,40),('🚗',84,64,56,-24)],'','to be continued',(230,200,120),(150,100,50))),
# ---- car people and the rest
("Check Engine",pic([('🚨',64,70,70)],'CHECK ENGINE','(it is gone)',(255,190,60),(130,60,0))),
("Turbo Noise",card('car guy','girlfriend: what are you thinking about?\nme: stututututu',(255,60,60))),
("Project Car",chart("project car",[("runs",.02),("almost runs",.1),("money inside it",1)],(60,200,120))),
("Speed Bump",pic([('🛹',64,76,74)],'LOWERED 40 CM','DEFEATED BY A PEBBLE',(210,210,230),(100,100,140),mx=19)),
("Forklift",pic([('🚜',64,72,84)],'FORKLIFT CERTIFIED','ladies.',(255,180,40),(140,70,0),mx=18)),
("GPS",post("GPS: in 200 m, make a\nU-turn.\nin your life.",[('🗺️',64,92,58)],h=46,sz=12.5,c0=(60,160,110))),
]
M2=[p for _,p in A]; N2=[n for n,_ in A]; M3=[p for _,p in B]; N3=[n for n,_ in B]
print(len(M2),len(M3))
def sheets():
    r=[]
    for m in (M2,M3):
        c=Image.new('RGB',(1024,1024),(20,10,30)); assert len(m)<=64,len(m)
        for i,x in enumerate(m): c.paste(x.convert('RGB').resize((128,128),Image.LANCZOS),((i%8)*128,(i//8)*128))
        r.append(c)
    return r
if __name__=='__main__':
    a,b=sheets(); c=Image.new('RGB',(2048,1024)); c.paste(a,(0,0)); c.paste(b,(1024,0)); c.save('/tmp/m23.png')

"""Custom stories using the original campaign-screen presentation."""
import struct
from png_profile import decode,require

SONGS={'':0,'base:music/unused-72':0x72,'base:music/unused-79':0x79,'base:music/unused-80':0x80}

def compile_presentation(root,campaign,maps,asset,tool):
    palette=asset(tool.manifest(root)['editor']['palette'])['colors'];records=[]
    def string(value,size):
        require(isinstance(value,str) and 0<len(value)<size and all(c=='\n' or 32<=ord(c)<=126 and c!='*' for c in value),'presentation text must be bounded printable ASCII')
        return value.encode('ascii').ljust(size,b'\0')
    def panel(event,index,title,text,image,duration,song):
        require(len(records)<32,'at most 32 campaign presentation panels')
        require(isinstance(title,str) and '\n' not in title,'presentation title must be a single line')
        require(isinstance(text,str) and text.count('\n')<=48,'presentation text allows at most 48 explicit line breaks')
        require(song in SONGS,'presentation music supports the three unused ROM tracks only')
        pixels=bytes(128*128*2)
        require(bool(image),'campaign stories require a 128x128 image')
        if image:
            im=decode(tool.safe_path(root,image).read_bytes(),palette)
            require((im['width'],im['height'])==(128,128) and not im['masked'],'presentation image must be opaque 128x128 indexed PNG')
            from asset_cache import bytes_result
            pixels=bytes_result('presentation',[palette,im],lambda:b''.join(struct.pack('<H',palette[c]) for c in im['pixels']),128*128*2)
        require(type(duration) is int and 1000<=duration<=600000,'presentation duration must be 1000..600000 ms')
        records.append(struct.pack('<5I',event,index,(duration*60+999)//1000,SONGS[song],bool(image))+string(title,64)+string(text,2048)+pixels)
    chapters={}
    for chapter in campaign['chapters']:
        require(isinstance(chapter,dict) and chapter.get('event') in ('intro','chapter-end','ending'),'unsupported campaign story event')
        event={'intro':0,'chapter-end':1,'ending':2}[chapter['event']]
        require(set(chapter)==({'event','cutscene','afterMap'} if event==1 else {'event','cutscene'}),'chapter-end needs afterMap and cutscene')
        if event==1:
            require(chapter['afterMap'] in maps[:-1],'chapter-end must follow a nonfinal campaign map')
            index=maps.index(chapter['afterMap'])
        else:index=0 if event==0 else len(maps)-1
        require((event,index) not in chapters,'duplicate campaign story event');chapters[event,index]=chapter['cutscene']
    for (event,index),identity in sorted(chapters.items()):
        cut=asset(identity);require(cut['format']=='ssa.cutscene' and not cut['overlay'] and cut['skip']=='allowed' and cut['replay']=='normal-entry','unsupported cutscene playback policy')
        palette=asset(cut['palette'])['colors']
        require(1<=len(cut['panels'])<=4,'story needs 1..4 panels')
        for p in cut['panels']:
            require(not set(p)-{'image','text','durationMs'},'story voice/subtitle adapters are not implemented')
            panel(event,index,campaign['title'],p.get('text',''),p.get('image',''),p['durationMs'],cut['music'])
    return b'SSAPRES2'+struct.pack('<II',len(records),0)+b''.join(records) if records else None

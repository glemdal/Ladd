#pragma once
#include "hid.h"
#include <array>
#include <algorithm>

using Sector = std::array<BYTE,255>;
inline unsigned checksum(const Sector& s) {
    unsigned short crc=0xffff;
    for(int i=0;i<253;i++){
        crc ^= s[i]<<8;
        for(int bit=0;bit<8;bit++)
            crc=(crc<<1)^((crc&0x8000)?0x1021:0);
    }
    return crc;
}
inline void seal(Sector& s){
    auto crc=checksum(s);
    s[253]=BYTE(crc>>8);
    s[254]=BYTE(crc);
}
inline bool valid(const Sector& s){
    return checksum(s)==unsigned(s[253]*256+s[254]) &&
           s[0]<=6 && s[1]<=3 && s[2]<5;
}
inline int dpi(const Sector& s,int axis=0){
    int i=4+5*s[2]+2*axis;
    return s[i]+256*s[i+1];
}
inline bool edit(Sector& s,int d,int wireless,int cable,int lift){
    if(!valid(s) || d<100 || d>32000 || d%50 || wireless<0 || wireless>6 ||
       cable<0 || cable>3 || lift<1 || lift>3) return false;
    int i=4+5*s[2];
    s[0]=BYTE(wireless);
    s[1]=BYTE(cable);
    s[i]=s[i+2]=BYTE(d);
    s[i+1]=s[i+3]=BYTE(d>>8);
    s[i+4]=BYTE(lift);
    seal(s);
    return true;
}

struct Mouse {
    HANDLE h;
    BYTE feature=0;
    BYTE reply[20]{};
    bool get(unsigned id,BYTE fn){
        BYTE root[20]{};
        return query(h,1,0,0,root,BYTE(id>>8),BYTE(id),12) && root[4] &&
               query(h,1,root[4],fn,reply,0,0,12);
    }
    bool namePart(int offset){
        BYTE root[20]{};
        return query(h,1,0,0,root,0,5,12) && root[4] &&
               query(h,1,root[4],16,reply,BYTE(offset),0,12);
    }
    bool command(BYTE fn,const BYTE* payload=nullptr,int count=0){
        BYTE packet[20]={17,1,feature,BYTE(fn|12)};
        if(count) memcpy(packet+4,payload,count);
        if(!transfer(h,packet,true,500))return false;
        DWORD start=GetTickCount();
        for(;;){
            DWORD elapsed=GetTickCount()-start;
            if(elapsed>=1500 || !transfer(h,reply,false,1500-elapsed))return false;
            if(!memcmp(packet,reply,4))return true;
            if(reply[1]==1 && reply[2]==255 && reply[3]==feature && reply[4]==packet[3])return false;
        }
    }
    int profile(){
        if(!query(h,1,0,0,reply,0x81,0,12) || !reply[4])return 0;
        feature=reply[4];
        if(!command(0) || reply[4]!=1 || reply[5]!=7 || reply[11]!=0 || reply[12]!=255)return 0;
        if(!command(0x20) || reply[4]!=1 || !command(0x40) || reply[4]!=0 ||
           reply[5]<1 || reply[5]>5)return 0;
        return reply[5];
    }
    bool read(BYTE id,Sector& out){
        for(int i=0;i<255;i+=16){
            BYTE offset=BYTE(i==240?239:i);
            BYTE args[]={0,id,0,offset};
            if(!command(0x50,args,4))return false;
            memcpy(out.data()+offset,reply+4,16);
        }
        return valid(out);
    }
};

// One complete format-7 transaction. Never retry a failed flash write.
template<class Link>
bool commit(Link& m,BYTE id,const Sector& s){
    if(!valid(s) || !id || id>5)return false;
    BYTE begin[]={0,id,0,0,0,255};
    if(!m.command(0x60,begin,6))return false;
    for(int i=0;i<255;i+=16)
        if(!m.command(0x70,s.data()+i,i==240?15:16))return false;
    if(!m.command(0x80))return false;
    Sector check{};
    return m.read(id,check) && check==s;
}

struct Snapshot {
    Sector bytes{};
    wchar_t path[512]{};
    BYTE id=0;
    wchar_t model[48]{};
    int liveX=0,liveY=0,hz=0,battery=-1,lift=0;
};

inline bool capture(Mouse& m,Snapshot& s){
    s.battery=-1;
    int n=m.profile();
    if(!n || !m.get(5,0) || m.reply[4]!=7 || !m.get(5,16) ||
       memcmp(m.reply+4,"PRO X 2",7)!=0)return false;
    s.id=BYTE(n);
    if(!m.read(s.id,s.bytes) || !m.get(0x2202,0x50))return false;
    s.lift=m.reply[13];
    s.liveX=m.reply[5]*256+m.reply[6];
    s.liveY=m.reply[9]*256+m.reply[10];
    if(!m.get(0x8061,0x20)||m.reply[4]>6)return false;
    s.hz=125<<m.reply[4];
    if(m.get(0x1004,16) && m.reply[4]<=100)s.battery=m.reply[4];
    return m.profile()==n;
}
// A live reading never grants access to the profile writer (id stays zero).
template<class Link>
bool readLive(Link& m,Snapshot& s){
    s={};
    if(!m.get(5,0))return false;
    {
        int length=m.reply[4];
        char name[48]{};
        if(length>0 && length<48){
            for(int i=0;i<length;i+=16){
                if(!m.namePart(i))return false;
                memcpy(name+i,m.reply+4,length-i<16?length-i:16);
            }
            MultiByteToWideChar(CP_UTF8,0,name,-1,s.model,48);
        }
    }
    bool original=!wcscmp(s.model,L"PRO X Wireless") || !wcscmp(s.model,L"PRO X SUPERLIGHT");
    if(original)wcscpy_s(s.model,48,L"Superlight");
    if(!wcscmp(s.model,L"PRO X 2"))wcscpy_s(s.model,48,L"Superlight 2");
    if(m.get(0x2201,0x20) && m.reply[4]==0){
        int dpi=m.reply[5]*256+m.reply[6];
        s.liveX=dpi?dpi:m.reply[7]*256+m.reply[8];
    }else if(m.get(0x2202,0x50)){
        s.liveX=m.reply[5]*256+m.reply[6];
        s.liveY=m.reply[9]*256+m.reply[10];
    }
    if(m.get(0x8060,0x10) && m.reply[4]>=1 && m.reply[4]<=8)
        s.hz=1000/m.reply[4];
    else if(m.get(0x8061,0x20) && m.reply[4]<=6)
        s.hz=125<<m.reply[4];
    if(!s.model[0])wcscpy_s(s.model,48,L"Logitech");
    return original || s.liveX || s.hz;
}

inline bool discover(Snapshot& out){
    int found=0;
    visitInterfaces([&](HANDLE h,const wchar_t* path){
        bool supported=wcsstr(path,L"pid_c54d")||wcsstr(path,L"pid_c09b");
        Mouse m{h};
        Snapshot s;
        if((supported && (capture(m,s)||capture(m,s))) || readLive(m,s)){
            wcscpy_s(s.path,512,path);
            out=s;
            ++found;
        }
    });
    return found==1;
}

inline bool editable(const Sector& s){
    if(!valid(s))return false;
    int d=dpi(s), lift=s[8+5*s[2]];
    return d==dpi(s,1) && d>=100 && d<=32000 && d%50==0 && lift>=1 && lift<=3;
}

inline bool allowedChange(const Sector& before,const Sector& after){
    if(!editable(before)||!editable(after)||before==after)return false;
    Sector expected=before;
    return edit(expected,dpi(after),after[0],after[1],after[8+5*after[2]]) && expected==after;
}

inline int storedRate(const Sector& bytes,const wchar_t* path){
    return 125<<bytes[wcsstr(path,L"pid_c09b")?1:0];
}

enum class SaveResult { Changed, LowBattery, BackupFailed, Unverified, Stored, Live, RateMismatch };

template<class Link,class Backup,class Read>
SaveResult writeProfile(Link& mouse,const Snapshot& initial,const Sector& next,Backup backup,Read read){
    Snapshot fresh;
    if(!allowedChange(initial.bytes,next) || !read(mouse,fresh) ||
       fresh.id!=initial.id || fresh.bytes!=initial.bytes)return SaveResult::Changed;
    if(fresh.battery<20)return SaveResult::LowBattery;
    if(!backup(fresh))return SaveResult::BackupFailed;
    Sector check{};
    if(mouse.profile()!=fresh.id || !mouse.read(fresh.id,check) || check!=initial.bytes ||
       mouse.profile()!=fresh.id)return SaveResult::Changed;
    if(!commit(mouse,fresh.id,next))return SaveResult::Unverified;
    Snapshot live;
    if(!read(mouse,live))return SaveResult::Stored;
    if(live.id!=initial.id || live.bytes!=next)return SaveResult::Unverified;
    const int rate=storedRate(next,initial.path);
    if(live.hz!=rate)return SaveResult::RateMismatch;
    return live.liveX==dpi(next) && live.liveY==dpi(next,1) && live.hz==rate && live.lift==next[8+5*next[2]]
        ? SaveResult::Live : SaveResult::Stored;
}

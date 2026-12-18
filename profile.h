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
    int liveX=0,liveY=0,hz=0,battery=-1;
};

inline bool capture(Mouse& m,Snapshot& s){
    int n=m.profile();
    if(!n || !m.get(5,0) || m.reply[4]!=7 || !m.get(5,16) ||
       memcmp(m.reply+4,"PRO X 2",7)!=0)return false;
    s.id=BYTE(n);
    if(!m.read(s.id,s.bytes) || !m.get(0x2202,0x50))return false;
    s.liveX=m.reply[5]*256+m.reply[6];
    s.liveY=m.reply[9]*256+m.reply[10];
    if(!m.get(0x8061,0x20)||m.reply[4]>6)return false;
    s.hz=125<<m.reply[4];
    if(m.get(0x1004,16) && m.reply[4]<=100)s.battery=m.reply[4];
    return m.profile()==n;
}
inline bool discover(Snapshot& out){
    int found=0;
    visitInterfaces([&](HANDLE h,const wchar_t* path){
        if(!wcsstr(path,L"pid_c54d")&&!wcsstr(path,L"pid_c09b"))return;
        Mouse m{h};
        Snapshot s;
        if(capture(m,s)||capture(m,s)){
            wcscpy_s(s.path,512,path);
            out=s;
            ++found;
        }
    });
    return found==1;
}


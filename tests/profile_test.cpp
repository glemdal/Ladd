#include "../apps/settings/profile.h"
#include <cassert>

struct Mock {
    Sector written{};
    int n=0, step=0, fail=-1;
    bool mismatch=false;
    bool command(BYTE fn,const BYTE* payload=nullptr,int size=0){
        if(step++==fail)return false;
        if(step==1)return fn==0x60 && size==6 && payload[1]==1 && payload[5]==255;
        if(step==18)return fn==0x80 && n==255;
        if(fn!=0x70 || size!=(step==17?15:16))return false;
        memcpy(written.data()+n,payload,size);
        n+=size;
        return true;
    }
    bool read(BYTE id,Sector& out){
        out=written;
        if(mismatch)out[40]^=1;
        return id==1 && step==18;
    }
};
struct FakeMouse:Mock {
    Sector before{};
    int active=1;
    int profile(){return active;}
    bool read(BYTE id,Sector& out){
        if(!step){out=before;return true;}
        return Mock::read(id,out);
    }
};

static void transactions(Sector first){
    Snapshot base{};
    base.id=1; base.bytes=first; base.battery=71;
    Sector target=first;
    assert(edit(target,100,6,2,1));
    for(int test=0;test<=14;++test){
        wcscpy_s(base.path,512,test==14?L"pid_c09b":L"pid_c54d");
        FakeMouse m;
        m.before=first;
        Snapshot s=base;
        auto next=target;
        if(test==1)s.battery=19;
        if(test==2)s.battery=-1;
        if(test==3)s.id=2;
        if(test==4)s.bytes=target;
        if(test==6)m.active=2;
        if(test==7)m.before=target;
        if(test==8){next[40]^=1;seal(next);}
        if(test==9)m.fail=4;
        if(test==12)s.battery=20;
        bool backed=false;
        auto save=[&](const Snapshot& copy){
            assert(!m.step && copy.bytes==first);
            backed=true;
            return test!=5;
        };
        auto captureFake=[&](FakeMouse&,Snapshot& out){
            out=s;
            if(m.step){
                out.bytes=target;out.liveX=out.liveY=test==10?800:100;
                out.hz=test==13?1000:test==14?500:8000;out.lift=1;
                return test!=11;
            }
            return true;
        };
        auto result=writeProfile(m,base,next,save,captureFake);
        if(test==13)assert(result==SaveResult::RateMismatch);
        else if(test==0 || test==12 || test==14)assert(result==SaveResult::Live);
        else if(test==1 || test==2)assert(result==SaveResult::LowBattery);
        else if(test==5)assert(result==SaveResult::BackupFailed);
        else if(test==9)assert(result==SaveResult::Unverified);
        else if(test==10 || test==11)assert(result==SaveResult::Stored);
        else assert(result==SaveResult::Changed);
        if(test>=1 && test<=8)assert(!m.step);
        if(m.step)assert(backed);
    }
}
int main(){
    Sector s{};
    s.fill(0xff);
    s[0]=3; s[1]=3; s[2]=0;
    seal(s);
    assert(edit(s,800,3,3,2));
    auto original=s;
    transactions(original);
    assert(!edit(s,801,3,3,2) && !edit(s,800,3,4,2) && !edit(s,800,7,3,2));
    assert(s==original);
    assert(edit(s,1600,6,2,1) && valid(s) && dpi(s)==1600 && dpi(s,1)==1600);
    for(int i=0;i<253;i++)
        if((i>=2 && i<=3)||i>=9)assert(s[i]==original[i]);
    Mock ok;
    assert(commit(ok,1,s) && ok.written==s);
    for(int i=0;i<18;i++){
        Mock bad;bad.fail=i;
        assert(!commit(bad,1,s) && bad.step==i+1);
    }
    Mock stale;stale.mismatch=true;
    assert(!commit(stale,1,s));
    assert(edit(s,800,3,3,2) && s==original);
    s[240]^=1;
    Mock corrupt;
    assert(!commit(corrupt,1,s) && !corrupt.step);
    for(int stage=0; stage<5; ++stage){
        auto a=original;
        a[2]=BYTE(stage);
        seal(a);
        for(int d=100;d<=32000;d+=50){
            auto b=a;
            int w=(d/50)%7, c=(d/50)%4, l=1+(d/50)%3;
            assert(edit(b,d,w,c,l) && valid(b) && dpi(b)==d && dpi(b,1)==d);
            assert(b[0]==w && b[1]==c && b[8+5*stage]==l);
            for(int j=2;j<253;j++)
                if(j<4+stage*5 || j>8+stage*5) assert(b[j]==a[j]);
        }
    }
    for(int d:{-1,0,50,99,101,31999,32001,32050,65535}){
        auto a=original;
        assert(!edit(a,d,3,3,2) && a==original);
    }
    for(int i=0;i<255;++i){
        auto a=original; a[i]^=1;
        assert(!valid(a));
    }
    for(int i:{0,6,255}){
        Mock invalid;
        assert(!commit(invalid,BYTE(i),original) && invalid.step==0);
    }
    for(int n:{-1,0,4,255}){
        auto a=original;
        assert(!edit(a,1000,3,3,n) && a==original);
    }
    puts("Profile tests passed");
}

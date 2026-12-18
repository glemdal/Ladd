#include "profile.h"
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
int main(){
    Sector s{};
    s.fill(0xff);
    s[0]=3; s[1]=3; s[2]=0;
    seal(s);
    assert(edit(s,800,3,3,2));
    auto original=s;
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
    puts("Profile tests passed");
}

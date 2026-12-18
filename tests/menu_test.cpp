#include "../apps/tray/main.cpp"
#include <cassert>

int main(int argc,char** argv){
    assert(argc==2);
    int mask=argv[1][0]-'0';
    HMENU menu=trayMenu();
    assert(menu);
    assert(GetMenuItemCount(menu)==5+(mask?1:0)+(mask&1)+((mask>>1)&1));
    for(int cmd=1;cmd<=5;cmd++){
        bool expected=cmd<=3 || (cmd==4 ? mask&1 : mask&2);
        assert((GetMenuState(menu,cmd,MF_BYCOMMAND)!=UINT(-1))==expected);
    }
    DestroyMenu(menu);
    return 0;
}

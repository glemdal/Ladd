#include "../apps/settings/settings.cpp"
#include <cassert>
int main(){
    Sector s{};
    seal(s);
    assert(edit(s,1000,3,3,2));
    auto h=CreateDialogW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(100),nullptr,dialogProc);
    assert(h);
    wchar_t caption[32]{};
    GetDlgItemTextW(h,112,caption,32);
    assert(!wcscmp(caption,L"Test polling rate"));
    base.bytes=s;
    base.id=1;
    showValues(h,s);
    wchar_t result[128];
    save(h);
    GetDlgItemTextW(h,108,result,128);
    assert(wcsstr(result,L"Already saved"));
    for(auto invalid:{L"",L"0",L"100x",L" 100",L"100000",L"150.0",L"32001",L"799"}){
        SetDlgItemTextW(h,104,invalid);
        save(h);
        GetDlgItemTextW(h,108,result,128);
        assert(wcsstr(result,L"Use 100"));
    }
    for(int id=105;id<=107;id++){
        showValues(h,s);
        SendDlgItemMessageW(h,id,CB_SETCURSEL,-1,0);
        save(h);
        GetDlgItemTextW(h,108,result,128);
        assert(wcsstr(result,L"Use 100"));
    }
    DestroyWindow(h);
    assert(!backup(base));
    wchar_t tmp[MAX_PATH],file[MAX_PATH];
    assert(GetTempPathW(MAX_PATH,tmp) && GetTempFileNameW(tmp,L"ldt",0,file));
    Sector copy;
    for(int len:{0,254,255,256}){
        auto f=_wfopen(file,L"wb");
        assert(f);
        fwrite(s.data(),1,len>255?255:len,f);
        if(len==256)fputc(0,f);
        fclose(f);
        assert(loadFile(file,copy)==(len==255));
    }
    DeleteFileW(file);
    puts("Dialog, input and backup checks passed");
}

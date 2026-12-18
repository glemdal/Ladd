#define LADD_EMBED_METER
#include "../apps/meter/meter.cpp"
#include <cassert>
int main(){
 Meter m;
 for(int n:{250,500}){
  for(int i=0;i<16;++i){m.reports[i]=n;m.travel[i]=1100;}
  assert(!m.complete(15) && m.complete(16) && m.result(16)==n*16);
  m.interrupted[8]=true;assert(!m.complete(16));m.interrupted[8]=false;
  m.travel[3]=0;assert(!m.complete(16));
 }
}

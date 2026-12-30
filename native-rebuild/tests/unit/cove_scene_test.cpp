#include "core/wallpaper/cove_scene.h"
#include <cstdio>
#include <fcntl.h>
#include <io.h>
#include <string>
#include <vector>
using namespace lume::wallpaper::scene;
int main(int argc,char**argv){
 if(argc>1){
  _setmode(_fileno(stdout),_O_BINARY);
  const int id=std::stoi(argv[1]), count=std::stoi(argv[2]), w=1920,h=1080;
  std::vector<unsigned> pixels(w*h);
  for(int i=0;i<count;++i){
   Draw(pixels.data(),w,h,id,i*6.283185307/count,.45f,.45f,.12f,16);
   if(fwrite(pixels.data(),4,pixels.size(),stdout)!=pixels.size())return 9;
  }
  return 0;
 }
 std::vector<unsigned> a(320*180),b(a);
 for(int i=1;i<=3;++i){
  Draw(a.data(),320,180,i,0,.5f,.5f,0,10);
  Draw(b.data(),320,180,i,.8,.5f,.5f,0,10);
  if(a==b)return 1;
  Draw(b.data(),320,180,i,0,.2f,.4f,0,10); if(a==b)return 2;
  Draw(b.data(),320,180,i,0,.5f,.5f,.85f,10); if(i==3&&a==b)return 3;
  Draw(b.data(),320,180,i,0,.5f,.5f,0,22); if(i==1&&a==b)return 4;
 }
 puts("scene interaction passed");
}

#include "storage.h"
#include <cassert>
#include <fstream>
#include <iostream>
#include <cmath>
#include <vector>
int main(){
  Rendered_Song a; a.BPM=100; a.sampleRate=44100; a.totalSamples=5000;
  Rendered_Channel c; c.key={"P1",1,1}; c.samples.resize(a.totalSamples);
  for(size_t i=0;i<c.samples.size();++i) c.samples[i]=std::sin(i*0.01);
  a.channels.push_back(c); c.key={"P2",2,2}; a.channels.push_back(c);
  a.measures.push_back({0,1,0,0}); a.measures.push_back({1,2,1,2300});
  const std::string path="/mnt/data/storage_reference/test.cache";
  for(int n=0;n<20;++n){
    assert(Save_Rendered_Song(a,path)==Storage_Result::Success);
    Rendered_Song b;
    assert(Load_Rendered_Song(path,b)==Storage_Result::Success);
    assert(b.channels.size()==2 && b.measures.size()==2 && b.channels[1].samples==a.channels[1].samples);
  }
  Rendered_Song untouched=a;
  {std::ofstream f(path,std::ios::binary|std::ios::trunc); f<<"BAD FILE";}
  assert(Load_Rendered_Song(path,untouched)!=Storage_Result::Success);
  assert(untouched.channels[0].samples==a.channels[0].samples);
  Storage_Limits limited; limited.maxFileBytes=100;
  assert(Save_Rendered_Song(a,path,limited)==Storage_Result::Invalid_Data);
  std::cout<<"storage tests OK\n";
}

#include "wire.h"
#include "pe.h"
#include <cassert>
#include <vector>
#include <cstdio>
#include <fstream>
#include <iterator>
using namespace hybrid;
int main(int argc,char** argv){
  Request q; q.op=Hello;q.serial=1;assert(valid(q));q.serial=0;assert(!valid(q));q.serial=1;q.op=Stop+1;assert(!valid(q));q.op=Count;
  Response r;r.serial=q.serial;assert(valid(q,r));uint32_t v=0;assert(!get(r,v));put(r,uint32_t(7));assert(get(r,v)&&v==7);r.serial++;assert(!valid(q,r));r.serial=q.serial;r.size=2049;assert(!valid(q,r));
  AdapterId a{};a.vendor=0x5143;a.versionHigh=0xffffffff;std::strcpy(a.description,"Adreno");put(r,a);AdapterId b{};assert(valid(q,r)&&get(r,b)&&!std::memcmp(&a,&b,sizeof(a)));
  std::vector<uint8_t> p(1024);auto w=[&](size_t o,auto val){std::memcpy(p.data()+o,&val,sizeof(val));};
  w(0,uint16_t(0x5a4d));w(60,uint32_t(64));w(64,uint32_t(0x4550));w(68,uint16_t(0x8664));w(70,uint16_t(1));w(84,uint16_t(240));w(86,uint16_t(0x2000));w(88,uint16_t(0x20b));w(196,uint32_t(16));w(280,uint32_t(4096));w(284,uint32_t(208));w(340,uint32_t(4096));w(344,uint32_t(512));w(348,uint32_t(512));w(512,uint32_t(208));w(712,uint64_t(0x1234));
  assert(arm64ecDll(p.data(),p.size()));for(size_t n=0;n<720;n++)assert(!arm64ecDll(p.data(),n));w(712,uint64_t(0));assert(!arm64ecDll(p.data(),p.size()));
  for(int i=1;i<argc;i++){std::ifstream f(argv[i],std::ios::binary);assert(f);std::vector<uint8_t> data((std::istreambuf_iterator<char>(f)),{});bool got=arm64ecDll(data.data(),data.size());std::printf("%s: %s\n",argv[i],got?"ARM64EC":"rejected");assert(got==(i==1));}
  std::puts("PASS: wire, CHPE metadata, truncated PE tests");
}

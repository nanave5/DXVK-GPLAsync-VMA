#include "wire.h"
#include "pe.h"
#include "devops.h"
#include "batch.h"
#include "async_ring.h"
#include <atomic>
#include <thread>
#include <cassert>
#include <vector>
#include <cstdio>
#include <fstream>
#include <iterator>
using namespace hybrid;
int main(int argc,char** argv){
  Request q; q.op=Hello;q.serial=1;assert(valid(q));q.serial=0;assert(!valid(q));q.serial=1;q.op=LastOp;assert(!valid(q));q.op=Count;
  q.bytes=MaxPayload;assert(valid(q));q.bytes=MaxPayload+1;assert(!valid(q));q.bytes=0;
  assert(vertexCount(4,2)==6&&vertexCount(5,2)==4&&vertexCount(99,1)==0);
  assert(Version==6&&sizeof(RectPair)==36);
  assert(indexedBytes(4,1,3,20,2)==66);
  assert(indexedBytes(4,1,3,20,4)==72);
  assert(!indexedBytes(4,1,3,20,1));
  assert(!indexedBytes(4,UINT32_MAX,3,20,4));
  assert(!indexedBytes(4,1,UINT32_MAX,UINT32_MAX,4));
  assert(!indexedBytes(4,1,0,20,2));
  assert(!indexedBytes(99,1,3,20,2));
  q.op=SurfaceLock;assert(valid(q));q.version=3;assert(!valid(q));q.version=Version;q.op=Count;
  assert(vertexCount(4,UINT32_MAX)==uint64_t(UINT32_MAX)*3);
  auto l=textureLayout(21,4,4);assert(l.pitch==16&&l.rows==4);
  l=textureLayout(0x31545844,5,7);assert(l.pitch==16&&l.rows==2);
  l=textureLayout(0x35545844,1,1);assert(l.pitch==16&&l.rows==1);
  l=textureLayout(113,16,4);assert(l.pitch==128&&l.rows==4);
  l=textureLayout(116,16,4);assert(l.pitch==256&&l.rows==4);
  l=textureLayout(0x32495441,5,7);assert(l.pitch==32&&l.rows==2);
  assert(!textureLayout(21,UINT32_MAX,UINT32_MAX).pitch&&!textureLayout(999,4,4).pitch);
  auto region=regionLayout(21,64,64,2,3,6,9);assert(region.pitch==16&&region.rows==6);
  assert(!regionLayout(21,64,64,-1,0,4,4).pitch);
  assert(!regionLayout(21,64,64,2,3,65,9).pitch);
  assert(!regionLayout(21,64,64,2,3,2,9).pitch);
  assert(!regionLayout(0x31545844,10,11,1,0,8,8).pitch);
  assert(!regionLayout(0x31545844,10,11,4,4,9,8).pitch);
  region=regionLayout(0x31545844,10,11,4,4,10,11);assert(region.pitch==16&&region.rows==2);
  BoundResult obj{3,5,16,20},obj2{};Response out;put(out,obj);assert(get(out,obj2)&&obj2.id==3&&obj2.kind==5&&obj2.offset==16&&obj2.stride==20);
  q.op=ApiEx;assert(valid(q));q.op=DeviceEx;assert(valid(q));q.op=BoundGet;assert(valid(q));q.op=Count;
  uint32_t vs[]={0xfffe0200,0x02000001,0,0,0x0000ffff};
  assert(shaderTokenCount(vs,5,3)==5&&!shaderTokenCount(vs,4,3)&&!shaderTokenCount(vs,5,4));
  uint32_t ps[]={0xffff0300,0x0001fffe,123,0x0000ffff};assert(shaderTokenCount(ps,4,4)==4);
  assert(validDeviceMethod(DevCall,M_SetFVF)&&!validDeviceMethod(DevGet,M_SetFVF));
  assert(validDeviceMethod(DevData,M_SetTransform)&&!validDeviceMethod(DevCall,M_SetTransform));
  // Mixed payload and status-only commands retain order and reject malformed batches.
  std::vector<uint8_t> batch;
  auto append=[&](BatchEntry e,const void* payload){auto at=batch.size();batch.resize(at+sizeof(e)+batchPadded(e.bytes));std::memcpy(batch.data()+at,&e,sizeof(e));if(e.bytes)std::memcpy(batch.data()+at+sizeof(e),payload,e.bytes);};
  BatchEntry state{};state.op=DevCall;state.args[0]=M_SetFVF;state.args[1]=0x44;append(state,nullptr);
  BatchEntry constant{};constant.op=DevData;constant.args[0]=M_SetPixelShaderConstantF;constant.args[2]=1;constant.bytes=16;float c[]={1,2,3,4};append(constant,c);
  assert(validateBatch({batch.data(),batch.size()},2));
  uint32_t visited=0;assert(walkBatch({batch.data(),batch.size()},2,[&](uint32_t i,const BatchEntry& e,PayloadView v){assert(i==visited++);if(i==0){assert(e.args[1]==0x44&&v.empty());}else assert(v.size()==16&&!std::memcmp(v.data(),c,16));return true;}));assert(visited==2);
  for(size_t n=0;n<batch.size();n++)assert(!validateBatch({batch.data(),n},2));
  assert(!validateBatch({batch.data(),batch.size()},0)&&!validateBatch({batch.data(),batch.size()},1)&&!validateBatch({batch.data(),batch.size()},3));
  auto corrupt=batch;uint32_t bad=Batch;std::memcpy(corrupt.data(),&bad,4);assert(!validateBatch({corrupt.data(),corrupt.size()},2));
  bad=0xffffffff;std::memcpy(corrupt.data()+sizeof(BatchEntry)+offsetof(BatchEntry,bytes),&bad,4);assert(!validateBatch({corrupt.data(),corrupt.size()},2));
  assert(!batchable(ResRelease,0)&&!batchable(DevGet,M_GetFVF)&&!batchable(DevPresent,0)&&!batchable(DevCall,M_EndScene));
  // Exercise actual ring framing, rollover, full/empty and concurrent FIFO.
  std::vector<uint8_t> ring(AsyncCapacity);
  BatchEntry packet{};packet.op=DevDrawUP;packet.bytes=MaxPayload;
  assert(asyncEntryValid(packet)&&asyncRecordSize(packet.bytes)<=AsyncCapacity);
  packet.bytes=MaxPayload+1;assert(!asyncEntryValid(packet));
  assert(asyncEligible(BufferUnlock,0)&&asyncEligible(ResRelease,0));
  assert(!asyncEligible(DevPresent,0)&&!asyncEligible(DevGet,M_GetFVF)&&!asyncEligible(BufferLock,0)&&!asyncEligible(SurfaceAction,1));
  packet=state;uint32_t cursor=0xfffffff0u;auto end=cursor+asyncRecordSize(packet.bytes);
  ringWrite(ring.data(),cursor,&packet,sizeof(packet));BatchEntry peek{};
  assert(asyncPeek(ring.data(),cursor,end,peek)&&peek.op==packet.op);
  assert(!asyncPeek(ring.data(),cursor,end-8,peek));assert(!asyncPeek(ring.data(),cursor,cursor+AsyncCapacity+8,peek));
  assert(asyncUsed(cursor+AsyncCapacity,cursor)==AsyncCapacity);
  constexpr uint32_t Records=20000;
  std::atomic<uint32_t> producer{cursor},consumer{cursor};
  std::thread reader([&]{std::vector<uint8_t> data(4096);for(uint32_t i=0;i<Records;i++){
    auto pos=consumer.load(std::memory_order_relaxed);uint32_t w;
    while((w=producer.load(std::memory_order_acquire))==pos)std::this_thread::yield();
    BatchEntry e{};assert(asyncPeek(ring.data(),pos,w,e));assert(e.args[1]==i&&e.bytes==1+(i%4096));
    ringRead(ring.data(),pos+sizeof(e),data.data(),e.bytes);
    for(uint32_t j=0;j<e.bytes;j++)assert(data[j]==uint8_t(i+j));
    consumer.store(pos+asyncRecordSize(e.bytes),std::memory_order_release);
  }});
  std::vector<uint8_t> data(4096);for(uint32_t i=0;i<Records;i++){
    BatchEntry e{};e.op=DevDrawUP;e.args[1]=i;e.bytes=1+(i%4096);auto pos=producer.load(std::memory_order_relaxed);auto n=asyncRecordSize(e.bytes);
    while(n>AsyncCapacity-asyncUsed(pos,consumer.load(std::memory_order_acquire)))std::this_thread::yield();
    for(uint32_t j=0;j<e.bytes;j++)data[j]=uint8_t(i+j);
    ringWrite(ring.data(),pos,&e,sizeof(e));ringWrite(ring.data(),pos+sizeof(e),data.data(),e.bytes);
    producer.store(pos+n,std::memory_order_release);
  }reader.join();assert(producer.load()==consumer.load());
  std::puts("PASS: asynchronous ring FIFO, wraparound, bounds and 20000 concurrent records");
  PresentParams pp{};pp.width=640;pp.height=480;pp.window=0x1234;assert(pp.width==640&&sizeof(pp)==56);
  Response r;r.serial=q.serial;assert(valid(q,r));uint32_t v=0;assert(!get(r,v));put(r,uint32_t(7));assert(get(r,v)&&v==7);r.serial++;assert(!valid(q,r));r.serial=q.serial;r.size=2049;assert(!valid(q,r));
  AdapterId a{};a.vendor=0x5143;a.versionHigh=0xffffffff;std::strcpy(a.description,"Adreno");put(r,a);AdapterId b{};assert(valid(q,r)&&get(r,b)&&!std::memcmp(&a,&b,sizeof(a)));
  std::vector<uint8_t> p(1024);auto w=[&](size_t o,auto val){std::memcpy(p.data()+o,&val,sizeof(val));};
  w(0,uint16_t(0x5a4d));w(60,uint32_t(64));w(64,uint32_t(0x4550));w(68,uint16_t(0x8664));w(70,uint16_t(1));w(84,uint16_t(240));w(86,uint16_t(0x2000));w(88,uint16_t(0x20b));w(196,uint32_t(16));w(280,uint32_t(4096));w(284,uint32_t(208));w(340,uint32_t(4096));w(344,uint32_t(512));w(348,uint32_t(512));w(512,uint32_t(208));w(712,uint64_t(0x1234));
  assert(arm64ecDll(p.data(),p.size()));for(size_t n=0;n<720;n++)assert(!arm64ecDll(p.data(),n));w(712,uint64_t(0));assert(!arm64ecDll(p.data(),p.size()));
  for(int i=1;i<argc;i++){std::ifstream f(argv[i],std::ios::binary);assert(f);std::vector<uint8_t> data((std::istreambuf_iterator<char>(f)),{});bool got=arm64ecDll(data.data(),data.size());std::printf("%s: %s\n",argv[i],got?"ARM64EC":"rejected");assert(got==(i==1));}
  std::puts("PASS: wire, CHPE metadata, truncated PE tests");
}

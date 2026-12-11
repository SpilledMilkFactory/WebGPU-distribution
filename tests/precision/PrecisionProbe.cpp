// Independent NG1 feasibility fixture. No DwarfEngine includes or libraries.
// This does not implement a production rasterizer or establish full PBR parity.
#include <webgpu/webgpu.h>
#ifdef NANITE_PROBE_WGPU
#include <webgpu/wgpu.h>
#endif
#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <span>
#include <string>
#include <thread>
#include <vector>

namespace {
void require(bool b,const char* message){if(!b)throw std::runtime_error(message);}
WGPUStringView text(const std::string& s){return {s.data(),s.size()};}
std::string str(WGPUStringView v){return std::string(v.data?v.data:"",v.data?v.length:0);}
struct Gpu {
 WGPUInstance instance=nullptr;WGPUAdapter adapter=nullptr;WGPUDevice device=nullptr;WGPUQueue queue=nullptr;
 std::atomic<unsigned> errors=0;bool done=false,success=false;WGPUErrorType scopeType=WGPUErrorType_NoError;std::string scopeMessage;
 std::vector<WGPUBuffer> buffers;std::vector<WGPUTexture> textures;std::vector<WGPUTextureView> views;
 std::vector<WGPUShaderModule> modules;std::vector<WGPUComputePipeline> computes;std::vector<WGPURenderPipeline> renders;
 std::vector<WGPUBindGroup> groups;std::vector<WGPUBindGroupLayout> layouts;
 ~Gpu(){
  for(auto v:groups)wgpuBindGroupRelease(v);
  for(auto v:computes)wgpuComputePipelineRelease(v);
  for(auto v:renders)wgpuRenderPipelineRelease(v);
  for(auto v:layouts)wgpuBindGroupLayoutRelease(v);
  for(auto v:modules)wgpuShaderModuleRelease(v);
  for(auto v:views)wgpuTextureViewRelease(v);
  for(auto v:textures)wgpuTextureRelease(v);
  for(auto v:buffers)wgpuBufferRelease(v);
  if(queue)wgpuQueueRelease(queue);
  if(device){wgpuDeviceDestroy(device);wgpuDeviceRelease(device);}
  if(instance)wgpuInstanceProcessEvents(instance);
  if(adapter)wgpuAdapterRelease(adapter);
  if(instance)wgpuInstanceRelease(instance);
 }
 void pump(){
#ifdef NANITE_PROBE_WGPU
  if(device)wgpuDevicePoll(device,false,nullptr);
#endif
  wgpuInstanceProcessEvents(instance);
 }
 void wait(){auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(20);
  while(!done && std::chrono::steady_clock::now()<deadline){pump();std::this_thread::sleep_for(std::chrono::milliseconds(1));}
  // Pending callback userdata must not outlive this process on timeout.
  if(!done){std::cerr<<"FAIL GPU callback timeout\n";std::_Exit(2);}
 }
 std::vector<WGPUFeatureName> optional(){
#ifdef NANITE_PROBE_WGPU
  return {static_cast<WGPUFeatureName>(WGPUNativeFeature_ShaderInt64),static_cast<WGPUFeatureName>(WGPUNativeFeature_ShaderInt64AtomicMinMax)};
#else
  return {WGPUFeatureName_AtomicVec2uMinMax};
#endif
 }
 void init(bool enabled){
  instance=wgpuCreateInstance(nullptr);require(instance,"instance creation failed");
  WGPURequestAdapterOptions options{};options.backendType=WGPUBackendType_Vulkan;options.powerPreference=WGPUPowerPreference_HighPerformance;
  WGPURequestAdapterCallbackInfo a{};a.mode=WGPUCallbackMode_AllowProcessEvents;a.userdata1=this;
  a.callback=[](WGPURequestAdapterStatus s,WGPUAdapter v,WGPUStringView m,void* p,void*){auto& g=*static_cast<Gpu*>(p);g.adapter=v;g.success=s==WGPURequestAdapterStatus_Success;g.done=true;if(!g.success)std::cerr<<str(m)<<'\n';};
  done=false;wgpuInstanceRequestAdapter(instance,&options,a);wait();require(success && adapter,"Vulkan adapter unavailable; no pass/skip substitution");
  WGPUAdapterInfo info{};wgpuAdapterGetInfo(adapter,&info);
  std::cout<<"ADAPTER device="<<str(info.device)<<" description="<<str(info.description)<<" vendor="<<info.vendorID<<" device_id="<<info.deviceID<<" backend="<<int(info.backendType)<<'\n';
  require(info.vendorID==0x10de && info.deviceID==0x2206,"NG1 physical RTX3080 profile required; software is a separate experiment");
  wgpuAdapterInfoFreeMembers(info);
  auto features=optional();for(auto f:features){std::cout<<"FEATURE "<<unsigned(f)<<" available="<<wgpuAdapterHasFeature(adapter,f)<<" requested="<<enabled<<'\n';require(!enabled || wgpuAdapterHasFeature(adapter,f),"required atomic feature unavailable");}
  WGPUDeviceDescriptor descriptor=WGPU_DEVICE_DESCRIPTOR_INIT;
  if(enabled){descriptor.requiredFeatureCount=features.size();descriptor.requiredFeatures=features.data();}
  descriptor.uncapturedErrorCallbackInfo.userdata1=this;
  descriptor.uncapturedErrorCallbackInfo.callback=[](WGPUDevice const*,WGPUErrorType,WGPUStringView m,void* p,void*){static_cast<Gpu*>(p)->errors++;std::cerr<<"UNEXPECTED "<<str(m)<<'\n';};
  WGPURequestDeviceCallbackInfo d{};d.mode=WGPUCallbackMode_AllowProcessEvents;d.userdata1=this;
  d.callback=[](WGPURequestDeviceStatus s,WGPUDevice v,WGPUStringView m,void* p,void*){auto& g=*static_cast<Gpu*>(p);g.device=v;g.success=s==WGPURequestDeviceStatus_Success;g.done=true;if(!g.success)std::cerr<<str(m)<<'\n';};
  done=false;wgpuAdapterRequestDevice(adapter,&descriptor,d);wait();require(success && device,"device request failed");queue=wgpuDeviceGetQueue(device);
  for(auto f:features)require(bool(wgpuDeviceHasFeature(device,f))==enabled,"device feature admission mismatch");
 }
 WGPUBuffer buffer(uint64_t bytes,WGPUBufferUsage usage){WGPUBufferDescriptor d{};d.size=bytes;d.usage=usage;auto b=wgpuDeviceCreateBuffer(device,&d);require(b,"buffer allocation");buffers.push_back(b);return b;}
 WGPUShaderModule shader(const std::string& s){WGPUShaderSourceWGSL w{};w.chain.sType=WGPUSType_ShaderSourceWGSL;w.code=text(s);WGPUShaderModuleDescriptor d{};d.nextInChain=&w.chain;auto m=wgpuDeviceCreateShaderModule(device,&d);require(m,"shader allocation");modules.push_back(m);pump();require(errors==0,"shader validation failed; command encoding stopped");return m;}
 WGPUComputePipeline compute(const std::string& s){WGPUComputePipelineDescriptor d{};d.compute.module=shader(s);d.compute.entryPoint={"main",4};auto p=wgpuDeviceCreateComputePipeline(device,&d);require(p,"compute pipeline allocation");computes.push_back(p);pump();require(errors==0,"compute validation failed; command encoding stopped");return p;}
 WGPUBindGroup bind(WGPUComputePipeline p,std::span<const WGPUBindGroupEntry> entries){auto l=wgpuComputePipelineGetBindGroupLayout(p,0);require(l,"bind layout");layouts.push_back(l);WGPUBindGroupDescriptor d{};d.layout=l;d.entryCount=entries.size();d.entries=entries.data();auto b=wgpuDeviceCreateBindGroup(device,&d);require(b,"bind allocation");groups.push_back(b);return b;}
 void submit(WGPUCommandEncoder e){auto c=wgpuCommandEncoderFinish(e,nullptr);require(c,"command finish");wgpuQueueSubmit(queue,1,&c);wgpuCommandBufferRelease(c);wgpuCommandEncoderRelease(e);}
 std::vector<uint32_t> read(WGPUBuffer b,uint64_t bytes){auto s=buffer(bytes,WGPUBufferUsage_MapRead|WGPUBufferUsage_CopyDst);auto e=wgpuDeviceCreateCommandEncoder(device,nullptr);wgpuCommandEncoderCopyBufferToBuffer(e,b,0,s,0,bytes);submit(e);return map(s,bytes);}
 std::vector<uint32_t> map(WGPUBuffer b,uint64_t bytes){done=false;success=false;WGPUBufferMapCallbackInfo c{};c.mode=WGPUCallbackMode_AllowProcessEvents;c.userdata1=this;c.callback=[](WGPUMapAsyncStatus s,WGPUStringView m,void* p,void*){auto& g=*static_cast<Gpu*>(p);g.success=s==WGPUMapAsyncStatus_Success;g.done=true;if(!g.success)std::cerr<<str(m)<<'\n';};wgpuBufferMapAsync(b,WGPUMapMode_Read,0,bytes,c);wait();require(success,"readback map failed");auto data=wgpuBufferGetConstMappedRange(b,0,bytes);require(data,"mapped bytes unavailable");std::vector<uint32_t> out(bytes/4);std::memcpy(out.data(),data,bytes);wgpuBufferUnmap(b);require(errors==0,"unexpected GPU validation errors");return out;}
 bool rejected(const std::string& s){wgpuDevicePushErrorScope(device,WGPUErrorFilter_Validation);compute(s);done=false;scopeMessage.clear();WGPUPopErrorScopeCallbackInfo cb{};cb.mode=WGPUCallbackMode_AllowProcessEvents;cb.userdata1=this;cb.callback=[](WGPUPopErrorScopeStatus status,WGPUErrorType type,WGPUStringView message,void* ptr,void*){auto& g=*static_cast<Gpu*>(ptr);g.success=status==WGPUPopErrorScopeStatus_Success;g.scopeType=type;g.scopeMessage=str(message);g.done=true;};wgpuDevicePopErrorScope(device,cb);wait();require(success,"error scope callback failed");std::cout<<"VALIDATION "<<scopeMessage<<'\n';return scopeType==WGPUErrorType_Validation;}
};
std::string atomicPrelude(){
#ifdef NANITE_PROBE_WGPU
 return "struct Result { minimum:atomic<u64>, maximum:atomic<u64> };\n";
#else
 return "enable atomic_vec2u_min_max;\nstruct Result { minimum:atomic<vec2u>, maximum:atomic<vec2u> };\n";
#endif
}
std::string atomicBody(const std::string& target,const std::string& words,bool maximum=false){
#ifdef NANITE_PROBE_WGPU
 return std::string(maximum?"atomicMax":"atomicMin")+"(&"+target+",(u64("+words+".y)<<32u)|u64("+words+".x));\n";
#else
 return std::string(maximum?"atomicStoreMax":"atomicStoreMin")+"(&"+target+","+words+");\n";
#endif
}
std::string visibilityShader(){return atomicPrelude()+R"(
struct Input { words:vec2u, bucket:u32, reserved:u32 };
@group(0) @binding(0) var<storage,read> inputs:array<Input>;
@group(0) @binding(1) var<storage,read_write> results:array<Result>;
@compute @workgroup_size(64) fn main(@builtin(global_invocation_id) gid:vec3u){
 if(gid.x>=arrayLength(&inputs)){return;}let v=inputs[gid.x];
)"+atomicBody("results[v.bucket].minimum","v.words")+atomicBody("results[v.bucket].maximum","v.words",true)+"}\n";}
// Reference admission policy from the existing visibility contract. GPU inputs
// are prevalidated; this helper is test-corpus construction, not library API.
bool fragmentWords(float z,uint32_t triangle,std::array<uint32_t,2>& words){
 if(!std::isfinite(z) || z<0 || z>=1 || triangle>=UINT32_MAX-1)return false;
 words={triangle+1,std::bit_cast<uint32_t>(z==0?0.f:z)};return true;
}
void visibility(Gpu& g){
 std::array<uint32_t,2> words{};
 require(fragmentWords(-0.f,0,words) && words[0]==1 && words[1]==0,"signed zero admission/canonicalization");
 require(fragmentWords(std::numeric_limits<float>::denorm_min(),UINT32_MAX-2,words) && words[0]==UINT32_MAX-1 && words[1]==1,"full identity/subnormal depth bits lost");
 for(float invalid:{-1.f,1.f,std::numeric_limits<float>::infinity(),-std::numeric_limits<float>::infinity(),std::numeric_limits<float>::quiet_NaN()})require(!fragmentWords(invalid,0,words),"invalid depth admitted");
 require(!fragmentWords(.5f,UINT32_MAX-1,words) && !fragmentWords(.5f,UINT32_MAX,words),"reserved visibility identity admitted");
 constexpr unsigned buckets=64,count=8192;struct Input {uint32_t low,high,bucket,reserved;};std::vector<Input> inputs(count);
 auto in=g.buffer(sizeof(Input)*count,WGPUBufferUsage_Storage|WGPUBufferUsage_CopyDst);auto out=g.buffer(buckets*16,WGPUBufferUsage_Storage|WGPUBufferUsage_CopyDst|WGPUBufferUsage_CopySrc);auto p=g.compute(visibilityShader());
 std::array<WGPUBindGroupEntry,2> entries{};entries[0].binding=0;entries[0].buffer=in;entries[0].size=sizeof(Input)*count;entries[1].binding=1;entries[1].buffer=out;entries[1].size=buckets*16;auto b=g.bind(p,entries);
 for(unsigned round=0;round<17;++round){std::vector<uint32_t> init(buckets*4);std::array<uint64_t,buckets> mins,maxs;mins.fill(UINT64_MAX);maxs.fill(0);
  for(unsigned i=0;i<buckets;++i){init[i*4]=init[i*4+1]=UINT32_MAX;}
  for(unsigned i=0;i<count;++i){uint32_t low=i*2654435761u+round,high=1u+(i%17u);const auto bucket=i%buckets;
   switch(round%8){case 1:high=0x3f000000u;break;case 2:high=(i%3u)?0x3f000001u:0x3f000000u;low=UINT32_MAX-i;break;case 3:high=(i%2u)?0x3f7fffffu:0u;break;case 4:low=high=UINT32_MAX;break;case 5:high=0x3f000000u;low=i%3u+1u;break;case 6:high=i;low=UINT32_MAX-i;break;case 7:high=0x3f000000u+(i%17u);low=UINT32_MAX-1-i;break;default:break;}
   if(round==16){constexpr uint32_t depths[]={0u,1u,0x3f000000u,0x3f000001u,0x3f7fffffu};require(fragmentWords(std::bit_cast<float>(depths[i%5]),UINT32_MAX-2-i,words),"semantic input admission");low=words[0];high=words[1];}
   inputs[i]={low,high,bucket,0};uint64_t v=(uint64_t(high)<<32)|low;mins[bucket]=std::min(mins[bucket],v);maxs[bucket]=std::max(maxs[bucket],v);
  }
  if(round>=8)std::reverse(inputs.begin(),inputs.end());
  wgpuQueueWriteBuffer(g.queue,in,0,inputs.data(),sizeof(Input)*count);wgpuQueueWriteBuffer(g.queue,out,0,init.data(),init.size()*4);
  auto e=wgpuDeviceCreateCommandEncoder(g.device,nullptr);auto pass=wgpuCommandEncoderBeginComputePass(e,nullptr);wgpuComputePassEncoderSetPipeline(pass,p);wgpuComputePassEncoderSetBindGroup(pass,0,b,0,nullptr);wgpuComputePassEncoderDispatchWorkgroups(pass,count/64,1,1);wgpuComputePassEncoderEnd(pass);wgpuComputePassEncoderRelease(pass);g.submit(e);
  auto got=g.read(out,buckets*16);for(unsigned i=0;i<buckets;++i){require(((uint64_t(got[i*4+1])<<32)|got[i*4])==mins[i],"minimum winner words mismatch");require(((uint64_t(got[i*4+3])<<32)|got[i*4+2])==maxs[i],"maximum winner words mismatch");}
 }
 std::cout<<"PASS visibility rounds=17 contenders=8192 buckets=64 exact_cpu_order=true semantic_boundary_controls=true\n";
}
void baseline(Gpu& g){auto p=g.compute("@group(0) @binding(0) var<storage,read_write> r:array<u32>; @compute @workgroup_size(1) fn main(){r[0]=0x12345678u;}");auto out=g.buffer(4,WGPUBufferUsage_Storage|WGPUBufferUsage_CopySrc);WGPUBindGroupEntry en{};en.binding=0;en.buffer=out;en.size=4;auto b=g.bind(p,std::span(&en,1));auto e=wgpuDeviceCreateCommandEncoder(g.device,nullptr);auto pass=wgpuCommandEncoderBeginComputePass(e,nullptr);wgpuComputePassEncoderSetPipeline(pass,p);wgpuComputePassEncoderSetBindGroup(pass,0,b,0,nullptr);wgpuComputePassEncoderDispatchWorkgroups(pass,1,1,1);wgpuComputePassEncoderEnd(pass);wgpuComputePassEncoderRelease(pass);g.submit(e);require(g.read(out,4)[0]==0x12345678u,"baseline compute mismatch");std::cout<<"PASS portable compute optional_features_disabled=true\n";}
#include "RendererProbe.inl"
}
int main(int argc,char** argv)try{
 require(argc==2,"usage: probe visibility|renderer|feature-disabled|feature-validation|exact-extension");std::string mode=argv[1];require(mode=="visibility" || mode=="renderer" || mode=="feature-disabled" || mode=="feature-validation" || mode=="exact-extension","unknown mode");Gpu g;g.init(mode=="visibility" || mode=="renderer" || mode=="exact-extension");
 if(mode=="visibility")visibility(g);else if(mode=="renderer")renderer(g);else if(mode=="feature-disabled")baseline(g);else if(mode=="exact-extension") {
 require(g.rejected("enable atomic_vec2u_min_max; @group(0) @binding(0) var<storage,read_write> r:array<atomic<vec2u>>; @compute @workgroup_size(1) fn main(){atomicStoreMin(&r[0],vec2u(1,2));}"),"exact extension unexpectedly accepted; update capability classification");std::cout<<"DIAGNOSTIC exact_atomic_vec2_extension=unsupported native_u64_is_separate=true\n";
 }else {require(g.rejected(visibilityShader()),"optional atomics admitted without required device feature");baseline(g);std::cout<<"PASS feature validation rejects optional shader without device feature\n";}
 require(g.errors==0,"unexpected errors");return 0;
}catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}

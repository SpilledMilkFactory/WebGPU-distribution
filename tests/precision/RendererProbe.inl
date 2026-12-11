// Bounded analytical triangle fixture, not a replacement production rasterizer.
// Positive-w triangles isolate coverage, winner ownership, native
// perspective UV interpolation and conventional Depth24Plus composition.
struct ProbeTriangle {std::array<std::array<float,4>,3> p{},uv{};std::array<uint32_t,4> tags{},reserved{};};
static_assert(sizeof(ProbeTriangle)==128);
const std::string sceneSchema=R"(
struct Triangle { positions:array<vec4f,3>, uv:array<vec4f,3>, tags:vec4u, reserved:vec4u };
@group(0) @binding(0) var<storage,read> triangles:array<Triangle>;
)";
std::string rasterFixture(){
#ifdef NANITE_PROBE_WGPU
 std::string pre="struct Winner { value:atomic<u64> };\n";
#else
 std::string pre="enable atomic_vec2u_min_max;\nstruct Winner { value:atomic<vec2u> };\n";
#endif
 return pre+sceneSchema+R"(
@group(0) @binding(1) var<storage,read_write> visibility:array<Winner>;
fn screen(p:vec4f)->vec2i {return vec2i(round((p.xy/p.w*vec2f(.5,-.5)+vec2f(.5))*8192.0));}
fn edge(a:vec2i,b:vec2i,p:vec2i)->i32 {let d=b-a;let q=p-a;return d.x*q.y-d.y*q.x;}
fn covered(a:vec2i,b:vec2i,p:vec2i)->bool {let e=edge(a,b,p);let d=b-a;return e>0 || (e==0 && (d.y<0 || (d.y==0 && d.x>0)));}
@compute @workgroup_size(64) fn main(@builtin(global_invocation_id) gid:vec3u){
 let pixel=gid.x%1024u;let index=gid.x/1024u;if(index>=arrayLength(&triangles)){return;}
 let t=triangles[index];if(t.tags.y!=0u){return;}
 let a=screen(t.positions[0]);var b=screen(t.positions[1]);var c=screen(t.positions[2]);
 if(edge(a,b,c)==0){return;}if(edge(a,b,c)<0){let tmp=b;b=c;c=tmp;}
 let p=vec2i(i32(pixel%32u)*256+128,i32(pixel/32u)*256+128);
 if(!covered(a,b,p) || !covered(b,c,p) || !covered(c,a,p)){return;}
 let fa=vec2f(a)/256.0;let fb=vec2f(screen(t.positions[1]))/256.0;let fc=vec2f(screen(t.positions[2]))/256.0;
 let sample=vec2f(p)/256.0;
 let area=(fb.x-fa.x)*(fc.y-fa.y)-(fb.y-fa.y)*(fc.x-fa.x);
 let ly=((fc.x-sample.x)*(fa.y-sample.y)-(fc.y-sample.y)*(fa.x-sample.x))/area;
 let lz=((fa.x-sample.x)*(fb.y-sample.y)-(fa.y-sample.y)*(fb.x-sample.x))/area;
 let za=t.positions[0].z/t.positions[0].w;let zb=t.positions[1].z/t.positions[1].w;let zc=t.positions[2].z/t.positions[2].w;
 let z=za+(zb-za)*ly+(zc-za)*lz;
 if(!(z>=0.0 && z<1.0)){return;}
 let words=vec2u(t.tags.x,bitcast<u32>(select(z,0.0,z==0.0)));
)"+atomicBody("visibility[pixel].value","words")+"}\n";
}
const std::string materialFixture=sceneSchema+R"(
@group(0) @binding(1) var<storage,read> visibility:array<vec2u>;
struct Vertex { @builtin(position) p:vec4f,@location(0) @interpolate(flat) id:u32,@location(1) uv:vec2f,@location(2) @interpolate(flat) conventional:u32 };
@vertex fn vertex(@builtin(vertex_index) id:u32)->Vertex {
 let t=triangles[id/3u];var o:Vertex;o.p=t.positions[id%3u];o.uv=t.uv[id%3u].xy;o.id=t.tags.x;o.conventional=t.tags.y;return o;
}
fn shade(v:Vertex)->vec4u {return vec4u(v.id,bitcast<u32>(v.p.z),bitcast<u32>(v.uv.x),bitcast<u32>(v.uv.y));}
@fragment fn reference(v:Vertex)->@location(0) vec4u {return shade(v);}
@fragment fn hybrid(v:Vertex)->@location(0) vec4u {
 if(v.conventional==0u && visibility[u32(v.p.y)*32u+u32(v.p.x)].x!=v.id){discard;}
 return shade(v);
}
)";
struct ProbeTarget {WGPUTexture color,depth;WGPUTextureView colorView,depthView;};
ProbeTarget target(Gpu& g){
 WGPUTextureDescriptor d=WGPU_TEXTURE_DESCRIPTOR_INIT;d.dimension=WGPUTextureDimension_2D;d.size={32,32,1};d.mipLevelCount=1;d.sampleCount=1;d.format=WGPUTextureFormat_RGBA32Uint;d.usage=WGPUTextureUsage_RenderAttachment|WGPUTextureUsage_CopySrc;
 ProbeTarget t{};t.color=wgpuDeviceCreateTexture(g.device,&d);require(t.color,"color target");g.textures.push_back(t.color);t.colorView=wgpuTextureCreateView(t.color,nullptr);g.views.push_back(t.colorView);
 d.format=WGPUTextureFormat_Depth24Plus;d.usage=WGPUTextureUsage_RenderAttachment;t.depth=wgpuDeviceCreateTexture(g.device,&d);require(t.depth,"depth target");g.textures.push_back(t.depth);t.depthView=wgpuTextureCreateView(t.depth,nullptr);g.views.push_back(t.depthView);return t;
}
WGPURenderPipeline renderPipeline(Gpu& g,WGPUShaderModule module,bool hybrid){
 WGPUColorTargetState color{};color.format=WGPUTextureFormat_RGBA32Uint;color.writeMask=WGPUColorWriteMask_All;
 WGPUFragmentState fragment{};fragment.module=module;fragment.entryPoint=hybrid?WGPUStringView{"hybrid",6}:WGPUStringView{"reference",9};fragment.targetCount=1;fragment.targets=&color;
 WGPUDepthStencilState depth=WGPU_DEPTH_STENCIL_STATE_INIT;depth.format=WGPUTextureFormat_Depth24Plus;depth.depthCompare=WGPUCompareFunction_Less;depth.depthWriteEnabled=WGPUOptionalBool_True;
 WGPURenderPipelineDescriptor d=WGPU_RENDER_PIPELINE_DESCRIPTOR_INIT;d.vertex.module=module;d.vertex.entryPoint={"vertex",6};d.fragment=&fragment;d.depthStencil=&depth;d.primitive.topology=WGPUPrimitiveTopology_TriangleList;d.primitive.cullMode=WGPUCullMode_None;d.multisample.count=1;d.multisample.mask=~0u;
 auto p=wgpuDeviceCreateRenderPipeline(g.device,&d);require(p,"render pipeline");g.renders.push_back(p);g.pump();require(g.errors==0,"render pipeline validation failed; encoding stopped");return p;
}
WGPUBindGroup renderBind(Gpu& g,WGPURenderPipeline p,WGPUBuffer triangles,uint64_t triangleBytes,WGPUBuffer visibility,bool hybrid){
 auto l=wgpuRenderPipelineGetBindGroupLayout(p,0);require(l,"render binding layout");g.layouts.push_back(l);
 std::array<WGPUBindGroupEntry,2> en{};en[0].binding=0;en[0].buffer=triangles;en[0].size=triangleBytes;en[1].binding=1;en[1].buffer=visibility;en[1].size=8192;
 WGPUBindGroupDescriptor d{};d.layout=l;d.entryCount=hybrid?2:1;d.entries=en.data();auto b=wgpuDeviceCreateBindGroup(g.device,&d);require(b,"render bind group");g.groups.push_back(b);return b;
}
void draw(Gpu& g,WGPUCommandEncoder e,const ProbeTarget& t,WGPURenderPipeline p,WGPUBindGroup b,uint32_t vertices){
 (void)g;WGPURenderPassColorAttachment color=WGPU_RENDER_PASS_COLOR_ATTACHMENT_INIT;color.view=t.colorView;color.loadOp=WGPULoadOp_Clear;color.storeOp=WGPUStoreOp_Store;color.clearValue={0,0,0,0};
 WGPURenderPassDepthStencilAttachment depth=WGPU_RENDER_PASS_DEPTH_STENCIL_ATTACHMENT_INIT;depth.view=t.depthView;depth.depthLoadOp=WGPULoadOp_Clear;depth.depthStoreOp=WGPUStoreOp_Store;depth.depthClearValue=1;
 WGPURenderPassDescriptor d{};d.colorAttachmentCount=1;d.colorAttachments=&color;d.depthStencilAttachment=&depth;auto pass=wgpuCommandEncoderBeginRenderPass(e,&d);wgpuRenderPassEncoderSetPipeline(pass,p);wgpuRenderPassEncoderSetBindGroup(pass,0,b,0,nullptr);wgpuRenderPassEncoderDraw(pass,vertices,1,0,0);wgpuRenderPassEncoderEnd(pass);wgpuRenderPassEncoderRelease(pass);
}
std::vector<uint32_t> readTarget(Gpu& g,const ProbeTarget& t){
 auto buffer=g.buffer(16384,WGPUBufferUsage_MapRead|WGPUBufferUsage_CopyDst);auto e=wgpuDeviceCreateCommandEncoder(g.device,nullptr);WGPUTexelCopyTextureInfo from{};from.texture=t.color;from.aspect=WGPUTextureAspect_All;WGPUTexelCopyBufferInfo to{};to.buffer=buffer;to.layout.bytesPerRow=512;to.layout.rowsPerImage=32;WGPUExtent3D size{32,32,1};wgpuCommandEncoderCopyTextureToBuffer(e,&from,&to,&size);g.submit(e);return g.map(buffer,16384);
}
void addTriangle(std::vector<ProbeTriangle>& out,std::array<std::array<float,2>,3> xy,float z,uint32_t id,bool native,bool perspective=false){
 ProbeTriangle t{};for(unsigned i=0;i<3;++i){float w=perspective?std::array<float,3>{.5f,1.f,2.f}[i]:1.f;t.p[i]={xy[i][0]*w,xy[i][1]*w,z*w,w};t.uv[i]={float(i==1),float(i==2),0,0};}t.tags={id,uint32_t(native),0,0};out.push_back(t);
}
void quad(std::vector<ProbeTriangle>& out,float left,float bottom,float right,float top,float z,uint32_t id,bool native,bool perspective=false){
 addTriangle(out,{{{left,bottom},{right,bottom},{right,top}}},z,id,native,perspective);
 addTriangle(out,{{{left,bottom},{right,top},{left,top}}},z,id+1,native,perspective);
}
void renderer(Gpu& g){
 require(uint32_t(.5f*65535.f)==uint32_t(.500002f*65535.f),"close-depth fixture does not expose u16 packing loss");
 auto raster=g.compute(rasterFixture());auto material=g.shader(materialFixture);auto reference=renderPipeline(g,material,false),hybrid=renderPipeline(g,material,true);
 unsigned totalPositive=0,totalOccluded=0,maxUlp=0;
 for(unsigned trial=0;trial<5;++trial){
  std::vector<ProbeTriangle> triangles;quad(triangles,-1,-1,1,1,.92f,900,true);quad(triangles,.125f,-1,.375f,1,.2f,902,true);
  // Far primitive IDs deliberately smaller: independent winner words would tear.
  quad(triangles,-.8125f,-.8125f,.8125f,.8125f,.500002f,2,false,(trial==2 || trial==4));
  quad(triangles,-.8125f,-.8125f,.8125f,.8125f,.5f,128,false,(trial==2 || trial==4));
  if(trial==1){quad(triangles,-.625f,-.5f,.625f,.5f,.375f,17,false);quad(triangles,-.625f,-.5f,.625f,.5f,.375f,99,false);}
  if(trial==3)addTriangle(triangles,{{{-1.25f,-.5f},{.75f,-.625f},{.25f,1.25f}}},.4f,64,false,true);
  if(trial==4)for(auto& t:triangles)if(t.tags[1]==0){for(auto& pos:t.p){float z=.45f+.03f*(pos[0]/pos[3])+.02f*(pos[1]/pos[3]);pos[2]=(z+(t.tags[0]<100?.000002f:0.f))*pos[3];}}
  uint64_t bytes=triangles.size()*sizeof(ProbeTriangle);auto input=g.buffer(bytes,WGPUBufferUsage_Storage|WGPUBufferUsage_CopyDst);wgpuQueueWriteBuffer(g.queue,input,0,triangles.data(),bytes);
  auto vis=g.buffer(8192,WGPUBufferUsage_Storage|WGPUBufferUsage_CopySrc|WGPUBufferUsage_CopyDst);std::vector<uint32_t> sentinel(2048,UINT32_MAX);wgpuQueueWriteBuffer(g.queue,vis,0,sentinel.data(),8192);
  std::array<WGPUBindGroupEntry,2> en{};en[0].binding=0;en[0].buffer=input;en[0].size=bytes;en[1].binding=1;en[1].buffer=vis;en[1].size=8192;auto cb=g.bind(raster,en);
  auto rb=renderBind(g,reference,input,bytes,vis,false),hb=renderBind(g,hybrid,input,bytes,vis,true);auto ref=target(g),actual=target(g),negative=target(g);
  auto e=wgpuDeviceCreateCommandEncoder(g.device,nullptr);draw(g,e,ref,reference,rb,uint32_t(triangles.size()*3));
  auto pass=wgpuCommandEncoderBeginComputePass(e,nullptr);wgpuComputePassEncoderSetPipeline(pass,raster);wgpuComputePassEncoderSetBindGroup(pass,0,cb,0,nullptr);wgpuComputePassEncoderDispatchWorkgroups(pass,uint32_t(triangles.size())*16,1,1);wgpuComputePassEncoderEnd(pass);wgpuComputePassEncoderRelease(pass);
  draw(g,e,actual,hybrid,hb,uint32_t(triangles.size()*3));g.submit(e);
  // Readback is after both real paths have been encoded/submitted, never a repair.
  auto expected=readTarget(g,ref),got=readTarget(g,actual),winners=g.read(vis,8192);unsigned positive=0,occluded=0,ulp=0;
  for(unsigned i=0;i<1024;++i){if(winners[i*2]==UINT32_MAX)require(winners[i*2+1]==UINT32_MAX,"torn empty visibility sentinel");require(expected[i*4]==got[i*4],"renderer winner/coverage/depth-composition mismatch");require(expected[i*4+2]==got[i*4+2] && expected[i*4+3]==got[i*4+3],"native perspective material UV mismatch");require(expected[i*4+1]==got[i*4+1],"native resolved depth changed");
   auto id=got[i*4];if(id>0 && id<900){++positive;auto a=expected[i*4+1],b=winners[i*2+1];auto delta=a>b?a-b:b-a;ulp=std::max(ulp,delta);require(delta<=8,"compute/native depth exceeded existing eight-ULP diagnostic bound");require(winners[i*2]==id,"compute winner not consumed");}else if((id==902 || id==903) && winners[i*2]!=UINT32_MAX)++occluded;
  }
  require(positive>=100 && occluded>=20,"fixture did not exercise positive hybrid pixels and native occlusion");
  wgpuQueueWriteBuffer(g.queue,vis,0,sentinel.data(),8192);e=wgpuDeviceCreateCommandEncoder(g.device,nullptr);draw(g,e,negative,hybrid,hb,uint32_t(triangles.size()*3));g.submit(e);auto cleared=readTarget(g,negative);unsigned changed=0;
  for(unsigned i=0;i<1024;++i){require(cleared[i*4]>=900,"clear-visibility negative still renders hybrid material");if(cleared[i*4]!=got[i*4])++changed;}
  require(changed==positive,"clear-visibility negative did not remove exact hybrid contribution");
  std::cout<<"CASE "<<trial<<" positive_hybrid_pixels="<<positive<<" native_occlusion_pixels="<<occluded<<" max_depth_ulp="<<ulp<<" material_exact=true clear_negative_removed="<<changed<<'\n';totalPositive+=positive;totalOccluded+=occluded;maxUlp=std::max(maxUlp,ulp);
 }
 std::cout<<"PASS renderer cases=5 positive_hybrid_pixels="<<totalPositive<<" native_occlusion_pixels="<<totalOccluded<<" max_depth_ulp="<<maxUlp<<" full_pbr_qualification=false\n";
}

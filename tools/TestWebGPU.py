#!/usr/bin/env python3
"""Independent native consumer for one exact archived profile. No engine needed."""
import argparse, json, os, subprocess, tempfile
from pathlib import Path
from DistributionCommon import digest,unpack,verify,save,checked
ROOT=Path(__file__).resolve().parents[1]

def test(artifacts,key,output):
    catalog=json.loads((ROOT/'packages.json').read_text());entries=[x for x in catalog['packages'] if x['key']==key]
    if len(entries)!=1:raise ValueError('Expected one exact catalog profile')
    item=entries[0];archive=artifacts/item['archive']
    if digest(archive)!=item['sha256']:raise ValueError('Archive mismatch')
    output.mkdir(parents=True,exist_ok=False)
    with tempfile.TemporaryDirectory(prefix='webgpu-consumer-') as temp:
        work=Path(temp);package=work/'package';package.mkdir();unpack(archive,package);manifest=verify(package,item['manifest_sha256'])
        source=work/'source';source.mkdir();backend=item['backend'];config=manifest['configuration']
        if backend=='dawn':code='#include <dawn/native/DawnNative.h>\n#include <iostream>\nint main(){ dawn::native::Instance instance; std::cout<<"Dawn native consumer\\n";return instance.Get()?0:1;}\n'
        else:code='#include <webgpu/webgpu.h>\n#include <webgpu/wgpu.h>\n#include <iostream>\nint main(){auto instance=wgpuCreateInstance(nullptr);if(!instance)return 1;std::cout<<"wgpu native version="<<wgpuGetVersion()<<"\\n";wgpuInstanceRelease(instance);}\n'
        (source/'main.cpp').write_text(code)
        (source/'CMakeLists.txt').write_text('cmake_minimum_required(VERSION 3.24)\nproject(IndependentNativeConsumer LANGUAGES CXX)\nset(CMAKE_CXX_STANDARD 20)\ninclude("'+str(ROOT/'cmake/DwarfEngineWebGPU.cmake')+'")\nadd_executable(consumer main.cpp)\ntarget_link_libraries(consumer PRIVATE webgpu)\nset_target_properties(consumer PROPERTIES BUILD_RPATH "$ORIGIN" BUILD_WITH_INSTALL_RPATH TRUE INSTALL_RPATH "$ORIGIN")\ntarget_copy_webgpu_binaries(consumer)\n')
        env=os.environ.copy()
        for name in ('LD_LIBRARY_PATH','LD_PRELOAD'):env.pop(name,None)
        commands=[['cmake','-S',str(source),'-B',str(work/'build'),'-DCMAKE_BUILD_TYPE='+config,'-DDWARFENGINE_WEBGPU_BACKEND='+backend,'-DDWARFENGINE_WEBGPU_PACKAGE_DIR='+str(package)],['cmake','--build',str(work/'build'),'--parallel','2'],[str(work/'build/consumer')],['ldd',str(work/'build/consumer')]]
        with (output/'consumer.log').open('w') as log:
            for command in commands:
                log.write('COMMAND '+str(command)+'\n');log.flush();checked(command,cwd=work,env=env,stdout=log,stderr=subprocess.STDOUT,timeout=90)
        library=work/'build'/Path(manifest['library']).name
        if digest(library)!=manifest['files'][manifest['library']]:raise ValueError('Runtime copy mismatch')
        result={'key':key,'archive_sha256':item['sha256'],'manifest_sha256':item['manifest_sha256'],'consumer_sha256':digest(work/'build/consumer'),'library_sha256':digest(library),'passed':True,'engine_sources_used':False,'backend_build_performed':False,'commands':commands,'scratch':str(work),'scratch_removed':False}
    result['scratch_removed']=not work.exists();save(output/'verification.json',result);print('PASS native consumer',key,flush=True)
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--artifacts',required=True,type=Path);p.add_argument('--key',required=True);p.add_argument('--output',required=True,type=Path);a=p.parse_args();test(a.artifacts.resolve(),a.key,a.output.resolve())

"""Synthetic import/containment controls; never load fixture native code."""
import hashlib, json, shutil, subprocess, sys, tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/'tools'))
from DistributionCommon import relative,save,digest

def main(case):
    with tempfile.TemporaryDirectory(prefix='webgpu-import-test-') as temp:
        work=Path(temp);wrapper=work/'wrapper';shutil.copytree(ROOT/'cmake',wrapper/'cmake')
        package=work/'package';package.mkdir()
        files={}
        for name in ('lib/libwebgpu_dawn.so','include/webgpu/webgpu.h','include/webgpu/webgpu_cpp.h','include/dawn/native/DawnNative.h','DAWN-LICENSE'):
            path=package/name;path.parent.mkdir(parents=True,exist_ok=True);path.write_text('synthetic; never load');files[name]=digest(path)
        manifest={'schema':1,'key':'Linux-x86_64-GNU-15.2.0-Release','revision':'test-revision','library':'lib/libwebgpu_dawn.so','backends':{'x11':True,'wayland':True},'files':files}
        save(package/'manifest.json',manifest)
        item={'key':'dawn-'+manifest['key'],'archive':'test.tar.gz','sha256':'0'*64,'manifest_sha256':digest(package/'manifest.json'),'revision':'test-revision'}
        save(wrapper/'packages.json',{'schema':1,'release':'test','packages':[item]})
        source=work/'src';source.mkdir();(source/'CMakeLists.txt').write_text('cmake_minimum_required(VERSION 3.24)\nproject(ImportTest NONE)\nset(CMAKE_SYSTEM_NAME Linux)\nset(CMAKE_SYSTEM_PROCESSOR x86_64)\nset(CMAKE_CXX_COMPILER_ID GNU)\nset(CMAKE_CXX_COMPILER_VERSION 15.2.0)\ninclude("'+str(wrapper/'cmake/DwarfEngineWebGPU.cmake')+'")\n')
        backend='dawn';config='Release';expected=''
        if case=='corrupt':(package/'lib/libwebgpu_dawn.so').write_text('changed');expected='file checksum mismatch'
        elif case=='manifest':(package/'manifest.json').write_text('{}');expected='manifest identity mismatch'
        elif case=='backend':backend='wgpu';expected='No qualified prebuilt'
        elif case=='configuration':config='Debug';expected='No qualified prebuilt'
        elif case=='extra':(package/'include/foreign.h').write_text('extra');expected='inventory changed'
        elif case=='traversal':
            for name in ('../outside','/absolute','a/../../outside','dir\\bad','a;b','a/./b'):
                try:relative(name)
                except ValueError:pass
                else:raise AssertionError('Unsafe path accepted')
            files['../outside']='0'*64;save(package/'manifest.json',manifest);item['manifest_sha256']=digest(package/'manifest.json');save(wrapper/'packages.json',{'schema':1,'release':'test','packages':[item]});expected='Unsafe WebGPU package path'
        elif case=='cache':
            cache=work/'cache';cache.mkdir();sha='0'*64;(cache/(sha+'.tar.gz')).write_text('corrupted archive')
            script=work/'cache.cmake';script.write_text('include("'+str(wrapper/'cmake/DwarfFetchArchive.cmake')+'")\ndwarf_fetch_archive("file:///never-download" "'+sha+'" "'+str(cache/'package')+'")\n')
            result=subprocess.run(['cmake','-P',str(script)],capture_output=True,text=True)
            assert result.returncode and 'Corrupt cached dependency archive' in result.stdout+result.stderr,result
            print('PASS',case);return
        elif case!='valid':raise ValueError(case)
        result=subprocess.run(['cmake','-S',str(source),'-B',str(work/'build'),'-DCMAKE_BUILD_TYPE='+config,'-DDWARFENGINE_WEBGPU_BACKEND='+backend,'-DDWARFENGINE_WEBGPU_PACKAGE_DIR='+str(package)],capture_output=True,text=True)
        text=result.stdout+result.stderr
        assert (result.returncode==0 if case=='valid' else result.returncode!=0 and expected in text),text
        print('PASS',case)
if __name__=='__main__':main(sys.argv[1])

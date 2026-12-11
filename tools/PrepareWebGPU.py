#!/usr/bin/env python3
"""Offline NG4 four-artifact packaging. Never compiles, commits or publishes."""
import argparse, json, shutil, tempfile, zipfile
from pathlib import Path
from DistributionCommon import archive,digest,relative,save,unpack,verify
ROOT=Path(__file__).resolve().parents[1]
RELEASE='dwarfengine-webgpu-v3'
DAWN='874000768be3a2846d116820bd436e6fbce60bdc'
WGPU='6aed50955d934ac36049ba8d002034841633ae02'
PROFILE='Linux-x86_64-GNU-15.2.0-'

def prepare(inputs,output):
    pins=json.loads((ROOT/'tools/webgpu-inputs.json').read_text())
    for name,item in pins.items():
        if digest(inputs/name)!=item['sha256']:raise ValueError('Pinned input mismatch: '+name)
    notice=inputs/'wgpu-notices'
    notice_pins=json.loads((ROOT/'tools/webgpu-notices.json').read_text())
    if {p.relative_to(notice).as_posix() for p in notice.rglob('*') if p.is_file()} != set(notice_pins):raise ValueError('Notice inventory mismatch')
    for name,sha in notice_pins.items():
        if digest(notice/name)!=sha:raise ValueError('Notice checksum mismatch')
    output.mkdir(parents=True,exist_ok=True)
    entries=[]
    for backend in ('dawn','wgpu'):
        for config in ('Debug','Release'):
            profile=PROFILE+config
            filename=f'Dawn-87400076-{profile}.tar.gz' if backend=='dawn' else f'WgpuNative-v29.0.1.1-{profile}.tar.gz'
            dest=output/filename
            if dest.exists():raise ValueError('Use a fresh output folder; '+filename+' exists')
            with tempfile.TemporaryDirectory(prefix='backend-package-',dir=output) as temp:
                stage=Path(temp)
                if backend=='dawn':
                    # Retain v2 bytes and manifests, including honest generated version provenance.
                    shutil.copyfile(inputs/filename,dest);unpack(dest,stage)
                else:
                    origin=f'wgpu-linux-x86_64-{config.lower()}.zip'
                    with zipfile.ZipFile(inputs/origin) as zipped:
                        names=set();total=0
                        for entry in zipped.infolist():
                            if entry.is_dir():continue
                            rel=relative(entry.filename)
                            if entry.filename in names or entry.file_size>1024**3:raise ValueError('Invalid ZIP entry')
                            names.add(entry.filename);total+=entry.file_size
                            if total>2*1024**3:raise ValueError('ZIP exceeds admission')
                            # Dynamic-only closure: static archive is deliberately not shipped.
                            if entry.filename=='lib/libwgpu_native.a':continue
                            target=stage/str(rel);target.parent.mkdir(parents=True,exist_ok=True)
                            with zipped.open(entry) as src,target.open('wb') as dst:shutil.copyfileobj(src,dst)
                    if (stage/'wgpu-native-meta/wgpu-native-git-tag').read_text().strip()!='v29.0.1.1':raise ValueError('wgpu version mismatch')
                    shutil.copytree(notice,stage/'notices/dependencies')
                    for name in ('LICENSE.MIT','LICENSE.APACHE'):
                        shutil.copyfile(inputs/'wgpu-source'/name,stage/'notices'/name)
                    shutil.copytree(inputs/'wgpu-source',stage/'provenance/wgpu-native')
                    manifest={'schema':1,'backend':'wgpu','revision':WGPU,'key':profile,'system':'Linux','architecture':'x86_64','configuration':config,
                        'library':'lib/libwgpu_native.so','import_library':'','runtime_files':[],
                        'origin':pins[origin],'producer':{'kind':'official gfx-rs/wgpu-native release','target':'x86_64-unknown-linux-gnu','ci_rust_requested':'1.91','rust_toolchain_file':'1.93; CI explicitly selects 1.91','recipe':'provenance/wgpu-native/.github/workflows/cd.yml','locally_rebuilt':False},
                        'qualified_consumer':{'compiler':'GNU','version':'15.2.0','language':'C++20','abi':'wgpu-native pinned C headers; no unqualified C++ wrapper'},
                        'qualification':'Candidate; Linux NVIDIA Vulkan precision/consumer evidence is separate; no other platform/API claim',
                        'files':{p.relative_to(stage).as_posix():digest(p) for p in sorted(stage.rglob('*')) if p.is_file()}}
                    save(stage/'manifest.json',manifest);archive(stage,dest)
                manifest=verify(stage)
                expected=DAWN if backend=='dawn' else WGPU
                if manifest['revision']!=expected or manifest['key']!=profile:raise ValueError('Wrong backend/configuration input')
                manifest_sha=digest(stage/'manifest.json');shutil.copyfile(stage/'manifest.json',output/(filename+'.manifest.json'))
            item={'key':backend+'-'+profile,'backend':backend,'revision':expected,'archive':filename,'sha256':digest(dest),'manifest_sha256':manifest_sha}
            entries.append(item);save(output/(filename+'.entry.json'),item)
    save(output/'packages.json',{'schema':1,'release':RELEASE,'packages':entries})
    print('Prepared four pinned backend packages:',output,flush=True)

def wrapper(output):
    with tempfile.TemporaryDirectory(prefix='webgpu-wrapper-',dir=output) as temp:
        stage=Path(temp)
        for name in ('CMakeLists.txt','LICENSE.txt','README.md','README-DwarfEngine.md','packages.json','cmake','dawn','emdawnwebgpu','emscripten','wgpu-native','tools','tests'):
            src=ROOT/name
            if src.is_dir():shutil.copytree(src,stage/name,ignore=shutil.ignore_patterns('__pycache__','*.pyc'))
            else:shutil.copyfile(src,stage/name)
        dest=output/'DwarfEngine-WebGPU-distribution-v3.tar.gz';archive(stage,dest)
        print('Wrapper:',dest.name,digest(dest),flush=True)
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--inputs',type=Path);p.add_argument('--output',required=True,type=Path);p.add_argument('--wrapper-only',action='store_true');a=p.parse_args()
    if a.wrapper_only:wrapper(a.output.resolve())
    elif a.inputs:prepare(a.inputs.resolve(),a.output.resolve())
    else:p.error('--inputs required')

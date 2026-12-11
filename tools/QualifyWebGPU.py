#!/usr/bin/env python3
"""USER-RUN complete NG4 distribution qualification; --targeted is focused development only.

Independent of DwarfEngine. Uses archived packages, no backend compilation. Does
not publish/commit or claim engine integration. All large scratch is scoped/drained.
"""
import argparse, datetime, json, os, subprocess, sys, tempfile, xml.etree.ElementTree as ET
from pathlib import Path
from DistributionCommon import digest,save,unpack,verify,checked
ROOT=Path(__file__).resolve().parents[1]

def sources():
    return {str(p.relative_to(ROOT)):digest(p) for name in ('cmake','tools','tests') for p in sorted((ROOT/name).rglob('*')) if p.is_file() and p.suffix not in ('.pyc',) and '__pycache__' not in p.parts}|{'packages.json':digest(ROOT/'packages.json')}

def run(command,output,name):
    print('COMMAND',*[str(x) for x in command],flush=True)
    with (output/(name+'.log')).open('w') as log:checked(command,env=environment(),stdout=log,stderr=subprocess.STDOUT,timeout=300)

def environment():
    env=os.environ.copy()
    for key in ('LD_LIBRARY_PATH','LD_PRELOAD','WGPU_BACKEND','WGPU_ADAPTER_NAME','VK_DRIVER_FILES','VK_ICD_FILENAMES','MESA_VK_DEVICE_SELECT','VK_INSTANCE_LAYERS','NANITE_TEST_DEPTH32'):env.pop(key,None)
    return env

def ctest(build,output,name,expected,regex=None):
    command=['ctest','--test-dir',build,'--output-on-failure','--output-junit',output/(name+'.xml')]
    if regex:command+=['-R',regex]
    run(command,output,name)
    cases=list(ET.parse(output/(name+'.xml')).getroot().iter('testcase'))
    names=[x.attrib['name'] for x in cases]
    if set(names)!=set(expected) or len(names)!=len(set(names)) or any(x.find('failure') is not None or x.find('error') is not None or x.find('skipped') is not None or x.attrib.get('status')!='run' for x in cases):raise ValueError('Incomplete/failed test inventory: '+name)
    # Retain output of passed GPU probes, including the actual device/precision evidence.
    (output/(name+'-detail.log')).write_bytes((build/'Testing/Temporary/LastTest.log').read_bytes())
    return {'passed':len(cases),'failed':0,'skipped':0,'tests':names,'seconds':sum(float(x.attrib['time']) for x in cases)}

def main(a):
    output=a.output.resolve();output.mkdir(parents=True,exist_ok=False)
    initial=sources();catalog=json.loads((ROOT/'packages.json').read_text())
    artifact_hashes={x['archive']:digest(a.artifacts/x['archive']) for x in catalog['packages']}
    result={'phase':'NG4','scope':'Independent Linux x86_64 GNU15.2 consumer/backend precision; NVIDIA RTX3080 Vulkan595.112.07; no engine integration','targeted':a.targeted,'source_sha256':initial,'archive_sha256':artifact_hashes,'profiles':{},'commands_policy':'No backend source build. Complete CTest execution is user-run only.','passed':False}
    scratch=None
    try:
        with tempfile.TemporaryDirectory(prefix='ng4-qualification-',dir=a.artifacts.parent) as temp:
            scratch=Path(temp)
            build=scratch/'import-tests';run(['cmake','-S',ROOT/'tests/distribution','-B',build],output,'imports-configure')
            names=('valid','corrupt','backend','traversal') if a.targeted else ('valid','corrupt','manifest','backend','configuration','extra','traversal','cache')
            result['imports']=ctest(build,output,'imports',['webgpu_distribution_'+x for x in names],'^webgpu_distribution_(valid|corrupt|backend|traversal)$' if a.targeted else None)
            for item in catalog['packages']:
                key=item['key'];backend=item['backend'];config=key.rsplit('-',1)[1]
                if artifact_hashes[item['archive']]!=item['sha256']:raise ValueError('Archive changed: '+key)
                run([sys.executable,'-B',ROOT/'tools/TestWebGPU.py','--artifacts',a.artifacts,'--key',key,'--output',output/(key+'-consumer')],output,key+'-consumer-run')
                package=scratch/key;package.mkdir();unpack(a.artifacts/item['archive'],package);verify(package,item['manifest_sha256'])
                build=scratch/(key+'-build');run(['cmake','-S',ROOT/'tests/precision','-B',build,'-DCMAKE_BUILD_TYPE='+config,'-DNANITE_PROBE_BACKEND='+backend,'-DNANITE_PROBE_PACKAGE='+str(package)],output,key+'-configure')
                run(['cmake','--build',build,'--parallel',a.jobs],output,key+'-build')
                modes=('visibility','renderer') if a.targeted else ('visibility','renderer','feature-disabled','feature-validation')+(('exact_extension',) if backend=='wgpu' else ())
                binary_before=digest(build/'nanite_precision_probe')
                entry=ctest(build,output,key,['nanite_precision_'+backend+'_'+x for x in modes],'^nanite_precision_.*_(visibility|renderer)$' if a.targeted else None)
                if digest(build/'nanite_precision_probe')!=binary_before:raise ValueError('Probe binary changed during qualification')
                verify(package,item['manifest_sha256'])
                entry.update({'binary_sha256':binary_before,'binary_unchanged':True,'package_unchanged':True,'archive_sha256':item['sha256'],'manifest_sha256':item['manifest_sha256']});result['profiles'][key]=entry
                # A profile is finished: discard its extracted payload/build before the next.
                __import__('shutil').rmtree(package);__import__('shutil').rmtree(build)
        result['source_unchanged']=sources()==initial
        result['archives_unchanged']=all(digest(a.artifacts/name)==sha for name,sha in artifact_hashes.items())
        result['passed']=result['source_unchanged'] and result['archives_unchanged']
    except Exception as error:
        result['error']=str(error);print('FAIL',error,flush=True)
    finally:
        result['scratch_removed']=scratch is not None and not scratch.exists()
        result['passed'] &= result['scratch_removed']
        save(output/'qualification.json',result);print('Evidence:',output,flush=True)
    return int(not result['passed'])
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--artifacts',required=True,type=Path);p.add_argument('--output',required=True,type=Path);p.add_argument('--targeted',action='store_true');p.add_argument('--jobs',type=int,default=int(os.environ.get('BUILD_JOBS','4')));a=p.parse_args()
    if not 1<=a.jobs<=4:p.error('Use1–4 jobs for this isolated qualification')
    a.artifacts=a.artifacts.resolve();sys.exit(main(a))

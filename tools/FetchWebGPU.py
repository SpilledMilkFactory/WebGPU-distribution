#!/usr/bin/env python3
"""Fetch pinned NG4 inputs/notices only. No backend builds or publication."""
import argparse, concurrent.futures, hashlib, io, json, shutil, tarfile, tempfile, urllib.request
from pathlib import Path
from DistributionCommon import digest,save,relative
ROOT=Path(__file__).resolve().parents[1]

def fetch(url,target,sha):
    target.parent.mkdir(parents=True,exist_ok=True)
    if target.exists():
        if digest(target)!=sha:raise ValueError('Corrupt cached input: '+str(target))
        return
    try:
        with urllib.request.urlopen(url,timeout=90) as src,target.with_name(target.name+'.partial').open('wb') as dst:shutil.copyfileobj(src,dst,1024*1024)
        if digest(target.with_name(target.name+'.partial'))!=sha:raise ValueError('Downloaded checksum mismatch: '+url)
        target.with_name(target.name+'.partial').rename(target)
    finally:target.with_name(target.name+'.partial').unlink(missing_ok=True)

def main(output):
    pins=json.loads((ROOT/'tools/webgpu-inputs.json').read_text());output.mkdir(parents=True,exist_ok=True)
    for name,item in pins.items():fetch(item['url'],output/str(relative(name)),item['sha256'])
    notices=output/'wgpu-notices';notices.mkdir(exist_ok=True)
    source=json.loads((ROOT/'tools/webgpu-notice-sources.json').read_text());expected=json.loads((ROOT/'tools/webgpu-notices.json').read_text())
    fetch('https://raw.githubusercontent.com/webgpu-native/webgpu-headers/673658bc2bd70ec39fc55ebe6bb0173cf6d0a603/LICENSE',notices/'WEBGPU-HEADERS-LICENSE',expected['WEBGPU-HEADERS-LICENSE'])
    def collect(item):
        name=item['crate'];folder=notices/name
        original={path:sha for path,sha in item['files'].items() if not path.startswith('upstream/')}
        if not all((folder/path).is_file() and digest(folder/path)==sha for path,sha in original.items()):
            # Temporary compressed crate is bounded and released before the next dependency.
            with tempfile.TemporaryDirectory(prefix='crate-notice-',dir=output) as temp:
                metadata=next(x for x in __import__('tomllib').loads((output/'wgpu-source/Cargo.lock').read_text())['package'] if x['name']+'-'+x['version']==name)
                blob=Path(temp)/'source.crate';fetch('https://static.crates.io/crates/'+metadata['name']+'/'+name+'.crate',blob,item['crate_sha256'])
                with tarfile.open(blob) as tar:
                    for path,sha in original.items():
                        relative(path);member=tar.getmember(name+'/'+path)
                        if not member.isfile():raise ValueError('Nonregular license input')
                        target=folder/path;target.parent.mkdir(parents=True,exist_ok=True)
                        with tar.extractfile(member) as src,target.open('wb') as dst:shutil.copyfileobj(src,dst)
                        if digest(target)!=sha:raise ValueError('License source mismatch')
        for item in item.get('supplemented_sources',[]):fetch(item['url'],folder/str(relative(item['path'])),item['sha256'])
    with concurrent.futures.ThreadPoolExecutor(max_workers=3) as pool:list(pool.map(collect,source))
    # Preserve exact checked inventory bytes as generated during the original audit.
    (notices/'inventory.json').write_bytes((ROOT/'tools/webgpu-notice-sources.json').read_bytes())
    for name,sha in expected.items():
        if digest(notices/str(relative(name)))!=sha:raise ValueError('Notice identity mismatch: '+name)
    print('Fetched four pinned inputs and all matching notices:',output)
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--output',type=Path,required=True);a=p.parse_args();main(a.output.resolve())

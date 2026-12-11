"""Bounded, deterministic backend artifact IO. No source builds or publication."""
import gzip, hashlib, json, tarfile
from pathlib import Path, PurePosixPath

def digest(path):
    with Path(path).open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()

def save(path, value):
    Path(path).write_text(json.dumps(value, indent=2, sort_keys=True)+'\n')

def relative(name):
    path=PurePosixPath(name)
    if path.is_absolute() or not path.parts or any(x in ('.','..') for x in name.split('/')) or '\\' in name or ';' in name or ':' in name:
        raise ValueError('Unsafe archive/resource path: '+name)
    return path

def unpack(archive, destination):
    with tarfile.open(archive) as tar:
        seen=set();size=0
        for member in tar:
            rel=relative(member.name)
            if not member.isfile() or member.name in seen:
                raise ValueError('Only unique regular files are allowed')
            seen.add(member.name);size+=member.size
            if size>2*1024**3:raise ValueError('Backend archive exceeds admission')
            target=destination/str(rel);target.parent.mkdir(parents=True,exist_ok=True)
            with tar.extractfile(member) as src,target.open('wb') as dst:
                while block:=src.read(1024*1024):dst.write(block)

def archive(source, output):
    if output.exists():raise ValueError('Refusing to overwrite archive: '+str(output))
    with output.open('wb') as raw,gzip.GzipFile(filename='',mode='wb',fileobj=raw,mtime=0) as compressed,tarfile.open(fileobj=compressed,mode='w') as tar:
        for p in sorted(source.rglob('*')):
            if p.is_symlink():raise ValueError('Symlink in package')
            if p.is_file():
                info=tar.gettarinfo(str(p),p.relative_to(source).as_posix())
                info.uid=info.gid=0;info.uname=info.gname='';info.mtime=0;info.mode=0o644
                with p.open('rb') as src:tar.addfile(info,src)

def verify(package, manifest_sha=None):
    if manifest_sha and digest(package/'manifest.json')!=manifest_sha:raise ValueError('Manifest checksum mismatch')
    manifest=json.loads((package/'manifest.json').read_text())
    if manifest['schema']!=1 or not manifest['files']:raise ValueError('Invalid manifest')
    actual={p.relative_to(package).as_posix() for p in package.rglob('*') if p.is_file()}
    if actual != set(manifest['files'])|{'manifest.json'}:raise ValueError('File inventory changed')
    for name,sha in manifest['files'].items():
        p=package/str(relative(name))
        if p.is_symlink() or not p.resolve().is_relative_to(package.resolve()) or digest(p)!=sha:
            raise ValueError('Resource checksum/containment failure: '+name)
    return manifest


def checked(command, **kwargs):
    """Drain the whole local Linux compiler/test process group before scratch cleanup."""
    import os, signal, subprocess
    timeout=kwargs.pop('timeout',300)
    with subprocess.Popen(list(map(str,command)),start_new_session=True,**kwargs) as process:
        try:
            status=process.wait(timeout=timeout)
            if status:raise subprocess.CalledProcessError(status,command)
        except BaseException:
            try:os.killpg(process.pid,signal.SIGTERM)
            except ProcessLookupError:pass
            try:process.wait(timeout=5)
            except subprocess.TimeoutExpired:
                try:os.killpg(process.pid,signal.SIGKILL)
                except ProcessLookupError:pass
                process.wait()
            raise

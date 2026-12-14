"""Build a public installer from a validated base and optional rebuilt hosts.

Inputs are explicit and offline. The validated base release is read-only. New
documentation, licence notices, source and inventories receive a new identity;
historical acceptance is not relabelled as final-artifact acceptance.
"""
from pathlib import Path,PurePosixPath
import argparse,datetime,hashlib,json,os,re,shutil,stat,subprocess,sys,zipfile
sys.dont_write_bytecode=True
from build_public_manuals import build as build_manuals
from stage_payload import (DOCUMENTS, NATIVE_EXTENSION_HEADERS, PRODUCT_VERSION,
                           is_scientific_example, obsolete_embedded_python_path,
                           stage_export_notice_helper, stage_upstream_notices)

PE={'.exe','.dll','.pyd','.mexw64'}
REBUILT_HOSTS=tuple('bin/'+name for name in (
    'pentarnion-studio.exe','penta-run.exe','penta-check.exe','penta-export.exe'))
PAGMO_LOCAL_RECEIPTS='licenses/pagmo-relink-kit/validation/'
NOTICES='''PENTARNION STUDIO - PUBLIC WINDOWS RELEASE

Copyright 2026 Alireza Poshtkohi and Susanne Pumplün.
First-party Studio implementation, documentation, examples and reusable helpers
are licensed under the Apache License, Version 2.0. The complete licence and
attribution notice are in licenses/Pentarnion/LICENSE and NOTICE. The matching
complete public implementation/build source is included under source/ and is
available at https://github.com/poshtkohi/pentarnion-studio.

User-authored models, scripts, inputs, data and results keep their authors' terms.
Studio runtime/helper files copied into generated Python/MATLAB bundles remain
Apache-2.0. Retain the companion runtime notices with each export. The
penta-export-with-notices.cmd helper can attach notices to earlier exports
using a separately installed Python. See documentation/PUBLIC-RELEASE-GUIDE.txt.

Third-party software retains its original copyrights and licences. Full notices,
matching compiler/Qt and selected LGPL corresponding sources, build/configuration
patches and the pagmo source/object relinking companion are supplied in licenses/.
GCC and binutils are GPL tools; selected GCC runtime files carry the GCC Runtime
Library Exception. Qt is dynamically linked; replacing compatible Qt libraries
is not blocked. The supplied first-party licence does not replace these terms.

The TIFF4.7.2 runtime has JBIG disabled, retaining the other baseline codecs and
ABI. JBIG-compressed TIFF input is intentionally unsupported. Exact source,
configuration and bounded codec/import proofs accompany this build.

This package retains the validated Windows scientific host, native modules, SDK
and toolchain bytes. The new package and installer hashes identify this public
build. Its own validation receipt lists the checks run for this installer.
The installer is unsigned. Checksums identify bytes, not publisher authentication.

Installation is per user and offline. No global PATH, system fonts, services or
administrator privileges are required. Optional Copilot sends only on explicit
user action. Writable examples are seeded in Documents/Pentarnion Studio/Examples;
existing work is never overwritten. Updates refuse busy installations and back
up changed owned files. Uninstall removes the verified owned application tree,
shortcuts and registration while preserving external work, credentials/recovery.
'''
GUIDE='''PUBLIC RELEASE, LICENCE AND EXPORT GUIDE

This edition contains the 1.0 Quick Start and Programming Fundamentals in PDF
and Word formats, plus offline HTML and editable Markdown editions. Open the
Quick Start PDF from the Start menu.

FIRST-PARTY SOURCE AND LICENCE
Studio and its reusable first-party runtime/helpers are Apache-2.0. Full terms,
NOTICE and redistribution guidance are under licenses/Pentarnion/. The complete
source ZIP is under source/; its exact source revision and SHA256 are recorded
in provenance/public-source.json. Native bridge, compiler/export implementations,
tests and editable packaging sources are included. No MATLAB SDK is distributed.

EXPORTED PROGRAMS
Run Python exports using a separately installed Python and the dependencies
listed with the generated files. Keep the runtime notices with the export.
For an earlier export without notices, run this helper from the application
directory with Python 3.11 or newer on PATH:
  penta-export-with-notices.cmd attach "C:\\your-work\\export-directory"
Or use the helper's export subcommand with --exporter and --target. See:
  penta-export-with-notices.cmd --help
The helper copies PENTARNION-RUNTIME-LICENSE.txt, PENTARNION-RUNTIME-NOTICE.txt
and PENTARNION-RUNTIME-README.txt without changing a scientific calculation or
overwriting different existing notices. It does not license your own scripts.
Retain other Python/MATLAB/toolchain/dependency notices where applicable.

VALIDATION BOUNDARY
The scientific executable/module/SDK byte identities are preserved from the
validated Windows release identified in provenance/base-release.json. Licence,
documentation, source, companion metadata and the installer itself are new.
The release validation receipt describes the actual additional checks. No
Windows10 VM, new Linux execution or native desktop stress test is implied.
'''

def sha(path):
    h=hashlib.sha256()
    with Path(path).open('rb') as stream:
        for data in iter(lambda:stream.read(4*1024*1024),b''):h.update(data)
    return h.hexdigest()

def regular(path):
    info=path.lstat()
    if stat.S_ISLNK(info.st_mode) or getattr(info,'st_file_attributes',0)&0x400:raise ValueError('Reparse input rejected: '+str(path))

def copy(source,target,expected=None):
    regular(source);target.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(source,target)
    if expected is not None and sha(target)!=expected:raise ValueError('Validated input identity changed: '+str(source))

def copy_tree(source,target,accept=lambda p:True):
    regular(source)
    for current,dirs,files in os.walk(source,followlinks=False):
        current=Path(current)
        for name in dirs:regular(current/name)
        for name in files:
            relative=(current/name).relative_to(source)
            if accept(relative):copy(current/name,target/relative)

def stage_rebuilt_hosts(payload, rebuild_bin, existing_inventory, patches):
    from patch_toolchain_manifests import patch_tree

    for name in REBUILT_HOSTS:
        if name not in existing_inventory:
            raise ValueError('Validated base is missing a host: '+name)
        build_host=rebuild_bin/Path(name).name
        with build_host.open('rb') as image:
            if image.read(2)!=b'MZ':
                raise ValueError('Expected a Windows executable: '+str(build_host))
        copy(build_host,payload/name)
    marker=payload/'.pentarnion-owned-application-staging'
    marker.write_text('PentarnionApplicationStaging-v1\n',encoding='utf-8')
    try:
        updated=patch_tree(payload,REBUILT_HOSTS,marker.name,'PentarnionApplicationStaging-v1',
                           'provenance/application-manifest-patches.json')
    finally:
        marker.unlink()
    patches['files']=[record for record in patches['files'] if record['path'] not in REBUILT_HOSTS]+updated
    return updated

def run(command,cwd,log):
    environment=dict(os.environ);environment['OMP_NUM_THREADS']='1';environment['OPENBLAS_NUM_THREADS']='1'
    result=subprocess.run(list(map(str,command)),cwd=cwd,env=environment,capture_output=True,timeout=1800,
        creationflags=subprocess.BELOW_NORMAL_PRIORITY_CLASS if os.name=='nt' else 0)
    Path(log).write_bytes(result.stdout+result.stderr)
    if result.returncode:raise RuntimeError('Command failed: '+str(command[0])+'\n'+(result.stdout+result.stderr).decode(errors='replace')[-5000:])

def source_archive(source,archive):
    with zipfile.ZipFile(archive) as z:
        names={entry.filename:entry for entry in z.infolist() if not entry.is_dir()}
        for name in names:
            path=PurePosixPath(name)
            if path.is_absolute() or '..' in path.parts or '\\' in name or ':' in name or path.parts[0]=='.git':raise ValueError('Invalid public source archive member')
            if not (source/name).is_file() or z.read(name)!=(source/name).read_bytes():raise ValueError('Public source archive differs from the reviewed tree: '+name)
        for name in ('LICENSE','NOTICE','CMakeLists.txt','src/algebra/pentarnion.cpp','packaging/repackage_public.py','packaging/build_public_manuals.py'):
            if name not in names or z.read(name)!=(source/name).read_bytes():raise ValueError('Source archive does not match reviewed source: '+name)
        if 'LICENSE-PENDING.md' in names:raise ValueError('Pending-licence marker in source archive')
        actual={p.relative_to(source).as_posix() for p in source.rglob('*') if p.is_file() and '.git' not in p.relative_to(source).parts}
        if actual!=set(names):raise ValueError('Use a clean extraction of the exact reviewed source ZIP; extra or missing source files are not accepted')
        return len(names)

def validated_base(base,lifecycle_receipt,workflows_receipt):
    identity=json.loads((base/'release-identity.json').read_text(encoding='utf-8-sig'))
    installer=identity['installer']
    if identity['version']!=PRODUCT_VERSION or identity.get('release_profile')!='scientific':
        raise ValueError('Use the matching stable scientific Windows base.')
    name=PurePosixPath(installer['name'])
    if name.name!=installer['name'] or '\\' in installer['name'] or ':' in installer['name']:
        raise ValueError('Invalid installer name in base identity.')
    if sha(base/'release'/name)!=installer['sha256']:
        raise ValueError('Validated installer identity changed.')
    lifecycle=json.loads(lifecycle_receipt.read_text(encoding='utf-8-sig'))
    workflows=json.loads(workflows_receipt.read_text(encoding='utf-8-sig'))
    if lifecycle['installer_sha256']!=installer['sha256']:
        raise ValueError('Lifecycle receipt belongs to a different installer.')
    test_root=Path(lifecycle['root']).resolve()
    if not all(test_root in Path(workflows[name]).resolve().parents for name in ('app','workspace')):
        raise ValueError('Workflow receipt belongs to a different lifecycle fixture.')
    for receipt in (lifecycle,workflows):
        if receipt['status']!='passed' or not receipt['checks'] or any(
                check['passed'] is not True for check in receipt['checks']):
            raise ValueError('A passing installed validation receipt is required.')
    audit_path=base/'source-and-dependency-audit.json'
    if sha(audit_path)!=identity['source_and_dependency_audit_sha256']:
        raise ValueError('Validated payload audit identity changed.')
    audit=json.loads(audit_path.read_text(encoding='utf-8-sig'))
    if audit['status']!='passed' or audit['failures']:
        raise ValueError('A passing payload audit is required.')
    documents={item['name']:item['sha256'] for item in identity['documents']}
    if len(identity['documents'])!=len(DOCUMENTS) or documents.keys()!=set(DOCUMENTS):
        raise ValueError('The base must identify the four approved 1.0 manual files.')
    inventory={item['path']:item['sha256'] for item in audit['inventory']}
    if any(inventory.get('documentation/'+name)!=digest for name,digest in documents.items()):
        raise ValueError('Manual hashes differ between the base identity and payload audit.')
    return installer, sum(len(x['checks']) for x in (lifecycle,workflows)), documents, audit

def refresh_licence_metadata(payload):
    changed=[]
    roots=('compiler-and-qt-sources','shipped-lgpl-sources','corresponding-sources-closure-supplement-v3','jkqtmathtext-sources','libtiff-no-jbig','pagmo-relink-kit')
    for name in roots:
        folder=payload/'licenses'/name;readme=folder/'README.txt'
        if not readme.is_file():continue
        old=readme.read_text(encoding='utf-8');new=old
        new=re.sub(r'private\s+Pentarnion','first-party Pentarnion',new,flags=re.I)
        new=new.replace('private development layout','original development layout')
        new=new.replace('installed app-local Python launcher','separately installed Python')
        new=new.replace('installed private Python launcher','separately installed Python')
        new=new.replace('<Studio>\\penta-python.exe','python')
        if name=='pagmo-relink-kit' and 'This package supports' in new:
            start=new.index('This package supports');end=new.index('\nCONTENTS',start)
            new=new[:start]+'''This companion supplies the exact pagmo source/build inputs and compiled
application objects for the verified LGPL library replacement/relink route.
Complete first-party implementation is also included in the public source ZIP
under source/ and is licensed under Apache-2.0; see licenses/Pentarnion/.
Third-party notices and LGPL rights remain applicable. Historical rebuild/relink
validation applies to the unchanged source, objects and library bytes. The
supplied recipes can independently verify these inputs.
'''+new[end:]
        if '\nPUBLIC RELEASE NOTE\n' not in new:
            new+='\nPUBLIC RELEASE NOTE\nComplete first-party Pentarnion implementation and editable build sources are\navailable at https://github.com/poshtkohi/pentarnion-studio under Apache-2.0.\nThis companion retains third-party source and notice rights.\n'
        if new!=old:readme.write_text(new,encoding='utf-8',newline='\n');changed.append(readme.relative_to(payload).as_posix())
    kit=payload/'licenses/pagmo-relink-kit';terms=kit/'BINARY-OBJECT-RELINK-TERMS.txt'
    relink=kit/'relink.py'
    if relink.is_file():
        original=relink.read_text(encoding='utf-8')
        updated=original.replace('Run using penta-python.exe.', 'Run using a separately installed Python.')
        if updated!=original:
            relink.write_text(updated,encoding='utf-8',newline='\n');changed.append(relink.relative_to(payload).as_posix())
    terms.write_text('''PENTARNION STUDIO - APPLICATION OBJECTS AND LIBRARY RELINKING

The first-party application objects and their complete corresponding readable
implementation are licensed under Apache-2.0; see licenses/Pentarnion/LICENSE
and NOTICE and the included complete source ZIP. You may use, copy, modify,
recombine and redistribute that first-party material under those terms.

The covered pagmo library and original third-party material retain their own
licences. Reverse engineering to debug modifications of LGPL-covered library
portions is permitted; this notice imposes no restriction on the applicable LGPL
replacement/relink rights. Apache-2.0 grants no product trademark licence beyond
its stated attribution terms. All material is supplied without warranty.
''',encoding='utf-8')
    changed.append(terms.relative_to(payload).as_posix())
    link_rule=kit/'build-recipes/original-link-rule.txt'
    if link_rule.is_file():
        original=link_rule.read_text(encoding='utf-8')
        portable=re.sub(r'[A-Za-z](?:\$)?:[/\\]+Users[/\\]+[^\r\n]*?[/\\]+code[/\\]+third-party(?=[/\\\s])','PENTA_DEPENDENCY_ROOT',original)
        if re.search(r'(?:[/\\]Users[/\\])',portable,re.I):raise ValueError('Unredacted personal path in the copied first-party link provenance')
        if portable!=original:
            link_rule.write_text(portable,encoding='utf-8',newline='\n');changed.append(link_rule.relative_to(payload).as_posix())
    manifest=kit/'kit-manifest.json';data=json.loads(manifest.read_text(encoding='utf-8-sig'))
    data['files']=[item for item in data['files'] if not item['file'].startswith('validation/')]
    for item in data['files']:
        p=kit/item['file'];item['sha256']=sha(p);item['bytes']=p.stat().st_size
    data['public_release_note']='First-party terms updated to Apache-2.0 with complete public source; original source/object/library byte identities preserved.'
    manifest.write_text(json.dumps(data,indent=2),encoding='utf-8')
    lines=[sha(kit/item['file'])+'  '+item['file'] for item in data['files']]
    lines += [sha(kit/name)+'  '+name for name in ('ROLE-ALLOWLIST.json','kit-manifest.json')]
    (kit/'SHA256SUMS.txt').write_text('\n'.join(lines)+'\n',encoding='utf-8')
    for name in roots:
        index=payload/'licenses'/name/'SHA256.json'
        if index.exists():
            mapping=json.loads(index.read_text(encoding='utf-8'))
            for path in mapping:mapping[path]=sha(index.parent/path)
            index.write_text(json.dumps(mapping,indent=2),encoding='utf-8')
    return changed

def refresh_companion_provenance(payload):
    provenance=payload/'provenance'
    path=provenance/'pagmo-relink-kit-inputs.json';data=json.loads(path.read_text(encoding='utf-8'))
    data['files']=[item for item in data['files'] if not item['path'].startswith('validation/')]
    for item in data['files']:item['sha256']=sha(payload/'licenses/pagmo-relink-kit'/item['path'])
    data['first_party_material']='Matching compiled relink objects; complete first-party implementation additionally supplied in source/ under Apache-2.0.'
    path.write_text(json.dumps(data,indent=2),encoding='utf-8')
    path=provenance/'vendor-materials.json';data=json.loads(path.read_text(encoding='utf-8'))
    data=[group for group in data if group['role']!='wheel-runtime-provenance']
    for group in data:
        if group['role']=='pagmo-relink-kit':
            group['files']=[item for item in group['files'] if not item['path'].startswith('validation/')]
        for item in group['files']:item['sha256']=sha(payload/'licenses'/group['role']/item['path'])
    path.write_text(json.dumps(data,indent=2),encoding='utf-8')

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    for option in ('base-release','source','source-archive','out','inno'):parser.add_argument('--'+option,type=Path,required=True)
    parser.add_argument('--lifecycle-receipt',type=Path,required=True)
    parser.add_argument('--workflows-receipt',type=Path,required=True)
    parser.add_argument('--base-payload',type=Path,
                        help='Verified payload from an isolated installation of the base installer')
    parser.add_argument('--rebuilt-bin',type=Path,
                        help='Use four host executables from the reviewed distribution-mode build')
    parser.add_argument('--source-revision',required=True);parser.add_argument('--stage-only',action='store_true');a=parser.parse_args()
    base=a.base_release.resolve();source=a.source.resolve();out=a.out.resolve();home=Path(__file__).resolve().parent
    base_payload=a.base_payload.resolve() if a.base_payload else base/'payload'
    if out.exists() or out==source or source in out.parents or out in source.parents or out==base or base in out.parents or out in base.parents:raise ValueError('Output must be a new directory outside the source checkout and immutable base release')
    if (source/'LICENSE-PENDING.md').exists() or not (source/'NOTICE').is_file():raise ValueError('Confirmed LICENSE and NOTICE are required')
    licence=(source/'LICENSE').read_bytes()
    if hashlib.sha256(licence.replace(b'\r\n',b'\n')).hexdigest()!='cfc7749b96f63bd31c3c42b5c471bf756814053e847c10f3eb003417bc523d30':raise ValueError('Expected the complete official Apache-2.0 licence')
    members=source_archive(source,a.source_archive)
    installer_identity,installed_checks,manual_hashes,audit=validated_base(base,a.lifecycle_receipt,a.workflows_receipt)
    out.mkdir(parents=True)
    run([sys.executable,'-B',source/'tools/audit-public-source.py','--root',source,'--release'],
        source,out/'public-source-audit.log')
    payload=out/'payload';payload.mkdir();preserved=[];omitted=[]
    baseline_inventory={record['path']:record['sha256'] for record in audit['inventory']}
    rebuilt_names=set(REBUILT_HOSTS) if a.rebuilt_bin else set()
    for record in audit['inventory']:
        name=record['path'];relative=PurePosixPath(name)
        if relative.is_absolute() or '..' in relative.parts or '\\' in name or ':' in name:raise ValueError('Invalid baseline inventory path')
        if (obsolete_embedded_python_path(name) or name.startswith(('documentation/','share/',PAGMO_LOCAL_RECEIPTS))
                or name in ('LICENSE-NOTICES.txt','RELEASE-NOTES.txt','provenance/document-manifest.json','provenance/example-source-identity.json')):
            omitted.append(name);continue
        original=base_payload/name
        if relative.parent.as_posix()=='bin/sdk/native-extensions/include' and relative.name in NATIVE_EXTENSION_HEADERS:
            reviewed=source/'sdk/native-extensions/include'/relative.name
            regular(original)
            regular(reviewed)
            if sha(original)!=record['sha256'] or original.read_bytes().replace(b'\r\n',b'\n')!=reviewed.read_bytes().replace(b'\r\n',b'\n'):
                raise ValueError('The native extension header differs from the reviewed source: '+name)
            copy(reviewed,payload/name)
        else:
            copy(original,payload/name,record['sha256'])
        if Path(name).suffix.lower() in PE and name not in rebuilt_names:
            preserved.append({'path':name,'sha256':record['sha256']})
    print('COPIED_VALIDATED_PAYLOAD',len(preserved),'PE images',flush=True)
    source_files=('LICENSE','NOTICE','THIRD_PARTY_NOTICES.md','docs/REDISTRIBUTION.md')
    for name in source_files:copy(source/name,payload/'licenses/Pentarnion'/Path(name).name)
    copy(source/'LICENSE',payload/'LICENSE');copy(source/'NOTICE',payload/'NOTICE')
    stage_upstream_notices(source, payload)
    stage_export_notice_helper(source, payload)
    copy(a.source_archive,payload/'source/Pentarnion-Studio-Source.zip')
    (payload/'source/README.txt').write_text('COMPLETE PUBLIC SOURCE\n\nSource revision: '+a.source_revision+'\nArchive SHA256: '+sha(a.source_archive)+'\n\nThis archive contains the complete readable first-party implementation, tests,\nexamples and editable build/packaging sources. Select PENTA_DISTRIBUTION_BUILD=ON\nfor the compiled-runtime distribution path used by the Windows host.\nBuild inputs/toolchain can affect binary bytes; bit-identical reconstruction\nis not claimed. See docs/BUILDING.md and packaging/README.md after extraction.\nThird-party corresponding sources and relink materials are under licenses/.\n',encoding='utf-8')
    help_root=payload/'share/pentarnion-studio'
    for path in source.glob('*'):
        if path.is_file() and path.suffix.lower() in ('.txt','.md') and path.name not in ('PLAN.txt',):copy(path,help_root/path.name)
    for folder in ('specs','docs'):
        copy_tree(source/folder,help_root/folder,lambda p:p.suffix.lower() in ('.txt','.md'))
    copy_tree(source/'assets/branding',help_root/'assets/branding',lambda p:p.suffix.lower() in ('.png','.ico','.svg','.txt'))
    examples=[]
    with zipfile.ZipFile(a.source_archive) as archive:
        for entry in archive.infolist():
            path=PurePosixPath(entry.filename)
            if entry.is_dir() or not is_scientific_example(path):continue
            data=archive.read(entry);target=help_root/Path(entry.filename);target.parent.mkdir(parents=True,exist_ok=True);target.write_bytes(data)
            examples.append({'path':entry.filename,'sha256':hashlib.sha256(data).hexdigest()})
    counts=build_manuals(source/'documentation/source',payload/'documentation')
    for name,digest in manual_hashes.items():
        copy(base_payload/'documentation'/name,payload/'documentation'/name,digest)
    guide=GUIDE
    notices=NOTICES
    if a.rebuilt_bin:
        guide=guide.replace('The scientific executable/module/SDK byte identities are preserved from the\nvalidated Windows release identified in provenance/base-release.json.',
                            'Studio and its command-line hosts were rebuilt from the source revision above.\nThe scientific modules and SDK come from the validated baseline recorded in\nprovenance/base-release.json.')
        notices=notices.replace('This package retains the validated Windows scientific host, native modules, SDK\nand toolchain bytes.',
                                'The Studio and command-line hosts were rebuilt. The scientific modules, SDK\nand toolchain match the validated Windows baseline.')
    (payload/'documentation/PUBLIC-RELEASE-GUIDE.txt').write_text(guide,encoding='utf-8')
    doc_manifest=payload/'documentation/document-manifest.json'
    documents=json.loads(doc_manifest.read_text(encoding='utf-8'))
    documents['approved_1_0_pdf_docx']=manual_hashes
    documents['files']=[{'name':p.name,'sha256':sha(p),'bytes':p.stat().st_size} for p in sorted(doc_manifest.parent.iterdir()) if p.is_file() and p!=doc_manifest]
    doc_manifest.write_text(json.dumps(documents,indent=2),encoding='utf-8')
    changes=refresh_licence_metadata(payload)
    refresh_companion_provenance(payload)
    (out/'LICENSE-NOTICES.txt').write_text(notices,encoding='utf-8');copy(out/'LICENSE-NOTICES.txt',payload/'LICENSE-NOTICES.txt')
    notes='PENTARNION STUDIO '+PRODUCT_VERSION+' - APACHE-2.0 PUBLIC WINDOWS RELEASE\n\n'+notices+'\nThe public source revision is '+a.source_revision+'.\nOpen the Quick Start and Programming Fundamentals PDFs from the Start menu.\n'
    (payload/'RELEASE-NOTES.txt').write_text(notes,encoding='utf-8')
    public_source={'source_revision':a.source_revision,'source_zip_sha256':sha(a.source_archive),'source_archive_members':members,'source_included':'source/Pentarnion-Studio-Source.zip','first_party_licence':'Apache-2.0','LICENSE_sha256':sha(source/'LICENSE'),'NOTICE_sha256':sha(source/'NOTICE')}
    provenance=payload/'provenance'
    manifest_patches=provenance/'application-manifest-patches.json'
    patches=json.loads(manifest_patches.read_text(encoding='utf-8')) if manifest_patches.is_file() else {'files':[]}
    patches['files']=[record for record in patches['files'] if not obsolete_embedded_python_path(record['path'])]
    rebuilt=stage_rebuilt_hosts(payload,a.rebuilt_bin.resolve(),baseline_inventory,patches) if a.rebuilt_bin else []
    if manifest_patches.is_file() or rebuilt:
        manifest_patches.write_text(json.dumps(patches,indent=2),encoding='utf-8')
    (provenance/'public-source.json').write_text(json.dumps(public_source,indent=2),encoding='utf-8')
    (provenance/'base-release.json').write_text(json.dumps({'format':'Validated Windows binary provenance, not new installer acceptance','installer':installer_identity,'historical_installed_checks':installed_checks,'preserved_PE_files':preserved,'rebuilt_hosts':rebuilt,'current_desktop_retested':False},indent=2),encoding='utf-8')
    (provenance/'example-source-identity.json').write_text(json.dumps({'source_zip_sha256':sha(a.source_archive),'files':examples},indent=2),encoding='utf-8')
    (provenance/'public-notice-updates.json').write_text(json.dumps({'first_party_notice_updates':changes,'signed_upstream_archives_modified':False,'scientific_binaries_modified':bool(rebuilt)},indent=2),encoding='utf-8')
    copy(payload/'documentation/document-manifest.json',provenance/'document-manifest.json')
    for name in ('installer.iss','update_managed_application.iss','uninstall_managed_application.iss','audit_payload.py','pe_imports.py','stage_payload.py','repackage_public.py','build_public_manuals.py'):
        copy(home/name,out/name)
    copy_tree(home/'assets',out/'assets')
    run([sys.executable,'-B',out/'audit_payload.py','--payload',payload,'--source',source,'--out',out/'source-and-dependency-audit.json'],out,out/'audit.log')
    new_audit=json.loads((out/'source-and-dependency-audit.json').read_text());actual={x['path']:x['sha256'] for x in new_audit['inventory']}
    if any(actual.get(x['path'])!=x['sha256'] for x in preserved):raise ValueError('Scientific/toolchain PE preservation failed')
    if any(actual.get(x['path'])!=x['patched_sha256'] for x in rebuilt):raise ValueError('Rebuilt host identity changed')
    published_manuals={name.removeprefix('documentation/'):digest for name,digest in actual.items()
                       if name.startswith('documentation/') and name.lower().endswith(('.docx','.pdf'))}
    if published_manuals!=manual_hashes:raise ValueError('The installed Word and PDF manuals must match the four approved 1.0 versions.')
    if any(name.lower().endswith('libjbig-0.dll') for name in actual):raise ValueError('Forbidden JBIG runtime reintroduced.')
    copy(out/'installation-manifest.json',payload/'installation-manifest.json')
    (out/'incoming-file-hashes.txt').write_text(''.join(p.relative_to(payload).as_posix().replace('/','\\')+'|'+sha(p)+'\n' for p in sorted(payload.rglob('*')) if p.is_file()),encoding='utf-8')
    copy(payload/'provenance/ml-owned-files.txt',out/'incoming-ml-owned-files.txt')
    receipt={'format':'Pentarnion public Windows repack','source':public_source,'preserved_PE_files':len(preserved),'old_files_replaced':len(omitted),'manual_counts':counts,'payload_files':new_audit['files'],'PE_imports':new_audit['pe_imports'],'audit':new_audit['status'],'scientific_host_rebuilt':bool(rebuilt),'rebuilt_hosts':rebuilt,'desktop_started':False,'status':'staged; final-artifact acceptance pending'}
    if not a.stage_only:
        run([a.inno.resolve(),'/Qp',out/'installer.iss'],out,out/'installer-build.log')
        installer=out/'release/Pentarnion Studio Installer.exe'
        receipt['installer']={'name':installer.name,'sha256':sha(installer),'bytes':installer.stat().st_size,'signed':False}
        (out/'SHA256SUMS.txt').write_text(receipt['installer']['sha256']+'  '+installer.name+'\n'+sha(a.source_archive)+'  Pentarnion-Studio-Source.zip\n',encoding='utf-8')
        receipt['status']='built; final-artifact acceptance pending'
    (out/'public-build-receipt.json').write_text(json.dumps(receipt,indent=2),encoding='utf-8')
    print(json.dumps(receipt,indent=2))
if __name__=='__main__':main()

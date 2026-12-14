"""Small source/notice-boundary tests. No GUI, numerical solve or network use."""
from pathlib import Path
import argparse,hashlib,html.parser,importlib.util,json,re,shutil,struct,subprocess,sys,tempfile,unittest
sys.dont_write_bytecode=True

HERE=Path(__file__).resolve().parent
spec=importlib.util.spec_from_file_location('public_manuals',HERE/'build_public_manuals.py')
manuals=importlib.util.module_from_spec(spec);spec.loader.exec_module(manuals)

def pe_with_import(name):
    data=bytearray(512)
    data[:2]=b'MZ'
    struct.pack_into('<I',data,0x3c,0x40)
    data[0x40:0x44]=b'PE\0\0'
    options=0x58
    struct.pack_into('<H',data,options,0x20b)
    struct.pack_into('<I',data,options+60,len(data))
    struct.pack_into('<II',data,options+120,0x150,40)
    struct.pack_into('<I',data,0x150+12,0x180)
    dependency=name.encode('ascii')+b'\0'
    data[0x180:0x180+len(dependency)]=dependency
    return data

class CodeText(html.parser.HTMLParser):
    def __init__(self):super().__init__(convert_charrefs=True);self.in_code=False;self.code=[]
    def handle_starttag(self,tag,attrs):
        if tag=='pre':self.in_code=True;self.code.append('')
    def handle_endtag(self,tag):
        if tag=='pre':self.in_code=False
    def handle_data(self,data):
        if self.in_code:self.code[-1]+=data

class PublicReleaseTests(unittest.TestCase):
    source=None
    work=None
    def test_manual_code_is_preserved(self):
        for name in ('quick-start','fundamentals'):
            text=(self.source/'documentation/source'/str(name+'.md')).read_text(encoding='utf-8')
            document,counts=manuals.render(text);parser=CodeText();parser.feed(document)
            original=re.findall(r'^```[^\n]*\n(.*?)\n```',text,re.M|re.S)
            self.assertTrue(original)
            for block in original:self.assertIn(block,parser.code)
            self.assertNotIn('<script',document.lower())
            self.assertEqual(counts['equations'],len(re.findall(r'^@equation ',text,re.M)))

    def audit_fixture(self,mode):
        if True:
            directory=tempfile.mkdtemp(prefix='penta-public-notice-fixture-',dir=self.work)
            root=Path(directory);payload=root/'payload';(payload/'runtime-sdk').mkdir(parents=True)
            (payload/'runtime-sdk/distribution-sdk.json').write_text(json.dumps({'files':{}}))
            (payload/'tools').mkdir();helper=self.source/'tools/export-with-notices.py'
            data=helper.read_bytes()+(b'\n# changed\n' if mode=='changed' else b'')
            (payload/'tools/export-with-notices.py').write_bytes(data)
            if mode=='extra':(payload/'tools/unapproved.py').write_text('print("unapproved")\n')
            if mode=='bundled-python':
                for relative in ('penta-python.exe','toolchain/python/Lib/site-packages/library.py',
                                 'bin/python314.dll','toolchain/package.whl','provenance/python-dependencies.lock.json',
                                 'licenses/wheel-runtime-provenance/README.txt',
                                 'licenses/Pentarnion/upstream-notices/python-wheels/old/LICENSE.txt'):
                    file=payload/relative
                    file.parent.mkdir(parents=True,exist_ok=True)
                    file.write_bytes(b'fixture')
            if mode.startswith('python-import-'):
                if mode=='python-import-core':
                    file=payload/'bin/penta-run.exe'
                else:
                    file=payload/'runtime-sdk/python/penta_export_runtime.pyd'
                file.parent.mkdir(parents=True,exist_ok=True)
                image=pe_with_import('python314.dll' if mode=='python-import-versioned' else 'python3.dll')
                file.write_bytes(image)
                if mode in ('python-import-export','python-import-versioned'):
                    (payload/'runtime-sdk/distribution-sdk.json').write_text(
                        json.dumps({'files':{'python/penta_export_runtime.pyd':hashlib.sha256(image).hexdigest()}}))
            if mode.startswith('extension-'):
                name='penta_native_extension.h'
                source_header=self.source/'sdk/native-extensions/include'/name
                target_header=payload/'bin/sdk/native-extensions/include'/name
                target_header.parent.mkdir(parents=True)
                data=source_header.read_bytes()
                if mode=='extension-changed':data+=b'\n// changed\n'
                target_header.write_bytes(data)
            if mode.startswith('editable-export-'):
                template=(self.source/'src/export/matlab_advanced_ode.inc').read_text(encoding='utf-8')
                body=re.search(r'R"([A-Za-z0-9_]{0,16})\((.*?)\)\1"',template,re.S)[2]
                line=next(line.strip() for line in body.splitlines()
                          if len(line.strip())>110 and not line.strip().startswith(('//','#')))
                name='penta-export.exe' if mode=='editable-export-host' else 'penta-run.exe'
                file=payload/'bin'/name
                file.parent.mkdir(parents=True)
                file.write_bytes(pe_with_import('kernel32.dll')+line.encode('utf-8'))
            process=subprocess.run([sys.executable,'-B',self.source/'packaging/audit_payload.py','--payload',payload,
                '--source',self.source,'--out',root/'audit.json'],capture_output=True,timeout=30)
            result=json.loads((root/'audit.json').read_text())
            return process.returncode,result
    def test_exact_licensed_notice_helper_is_allowed(self):
        code,result=self.audit_fixture('exact');self.assertEqual(code,0);self.assertFalse(result['failures'])
    def test_changed_notice_helper_is_rejected(self):
        code,result=self.audit_fixture('changed');self.assertNotEqual(code,0)
        self.assertTrue(any('identity mismatch' in x['reason'] for x in result['failures']))
    def test_unapproved_python_file_remains_rejected(self):
        code,result=self.audit_fixture('extra');self.assertNotEqual(code,0)
        self.assertTrue(any(x['file']=='tools/unapproved.py' for x in result['failures']))
    def test_embedded_python_and_its_distributions_are_rejected(self):
        code,result=self.audit_fixture('bundled-python')
        self.assertNotEqual(code,0)
        self.assertEqual(7,len([item for item in result['failures']
                                if item['reason']=='unexpected bundled Python runtime or dependency']))
    def test_export_extension_can_use_external_stable_python_abi(self):
        code,result=self.audit_fixture('python-import-export')
        self.assertEqual(code,0)
        self.assertEqual([{'file':'runtime-sdk/python/penta_export_runtime.pyd','dependency':'python3.dll',
                           'system':False,'resolved':None,'external_target_runtime':'CPython'}],result['imports'])
    def test_other_python_imports_remain_unresolved(self):
        for mode in ('python-import-core','python-import-versioned','python-import-unlisted'):
            with self.subTest(mode=mode):
                code,result=self.audit_fixture(mode)
                self.assertNotEqual(code,0)
                self.assertTrue(any(item['reason']=='unresolved PE import' for item in result['failures']))
    def test_installed_extension_header_matches_reviewed_source(self):
        code,result=self.audit_fixture('extension-exact')
        self.assertEqual(code,0)
        self.assertFalse(result['failures'])
        code,result=self.audit_fixture('extension-changed')
        self.assertNotEqual(code,0)
        self.assertTrue(any('native extension source identity mismatch' in x['reason'] for x in result['failures']))
    def test_target_templates_are_only_embedded_in_export_hosts(self):
        code,result=self.audit_fixture('editable-export-host')
        self.assertEqual(code,0)
        self.assertFalse(result['failures'])
        code,result=self.audit_fixture('editable-export-unrelated')
        self.assertNotEqual(code,0)
        self.assertTrue(any(x['file']=='bin/penta-run.exe' and
                            x['reason']=='embedded readable first-party support implementation'
                            for x in result['failures']))

if __name__=='__main__':
    parser=argparse.ArgumentParser();parser.add_argument('--source',type=Path,required=True);parser.add_argument('--work',type=Path,required=True);a=parser.parse_args()
    PublicReleaseTests.source=a.source.resolve();PublicReleaseTests.work=a.work.resolve();PublicReleaseTests.work.mkdir(parents=True,exist_ok=True)
    unittest.main(argv=[sys.argv[0]],verbosity=2)

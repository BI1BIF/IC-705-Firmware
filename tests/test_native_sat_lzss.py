"""Independent format/optimal-size checks for the native SAT host compressor."""
import functools
from pathlib import Path
import random
import shutil
import subprocess
import tempfile
import unittest
from tools.decode_705_main import lzss

ROOT=Path(__file__).resolve().parents[1]

@unittest.skipUnless(shutil.which('cc'),'requires a host C compiler')
class NativeLzssTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temp=tempfile.TemporaryDirectory();cls.folder=Path(cls.temp.name)
        cls.exe=cls.folder/'compress'
        subprocess.run(['cc','-O2','-Wall','-Wextra','-Werror',str(ROOT/'tools/lzss_optimal.c'),'-o',str(cls.exe)],check=True)
    @classmethod
    def tearDownClass(cls):cls.temp.cleanup()
    def encode(self,data):
        src,dst=self.folder/'in',self.folder/'out';src.write_bytes(data)
        subprocess.run([str(self.exe),str(src),str(dst)],check=True)
        packed=dst.read_bytes();decoded,used=lzss(packed,len(data))
        self.assertEqual(bytes(decoded),data);self.assertEqual(used,len(packed));return packed
    def test_ring_wrap_and_overlap(self):
        for data in [b'A'*10000,bytes(range(256))*40,b'ABCD'*1024+b'01234'+b'ABCD'*2000]:
            with self.subTest(length=len(data)):self.encode(data)
    def test_flag_overhead_against_exhaustive_parser(self):
        rng=random.Random(705)
        for n in range(1,42):
            data=bytes(rng.randrange(3) for _ in range(n))
            @functools.lru_cache(None)
            def cost(p,phase):
                if p==n:return 0
                best=1+cost(p+1,(phase+1)%8)
                for length in range(3,min(18,n-p)+1):
                    if any(data[j:j+length]==data[p:p+length] for j in range(max(0,p-4096),p)):
                        best=min(best,2+cost(p+length,(phase+1)%8))
                return (phase==0)+best
            self.assertEqual(len(self.encode(data)),cost(0,0))
    def test_binary_literals(self):
        rng=random.Random(181);self.encode(bytes(rng.randrange(256) for _ in range(16384)))

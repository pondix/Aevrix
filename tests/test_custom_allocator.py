"""C embedder hooks preserve budget, zero initialization and balanced release."""
import os, shutil, subprocess, sys, tempfile, unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
class CustomAllocator(unittest.TestCase):
    def test_custom_hooks(self):
        cc=os.environ.get('AEVRIX_CC') or os.environ.get('CC') or shutil.which('cc') or shutil.which('gcc') or shutil.which('clang')
        with tempfile.TemporaryDirectory() as d:
            p=Path(d);exe=p/('embedded.exe' if sys.platform=='win32' else 'embedded')
            source=p/'embed.c';source.write_text(r'''
#include "av_runtime.h"
#include <stdlib.h>
#include <stdio.h>
typedef struct { int a,f; } Counts;
static void *allocate(size_t n,void *ctx){Counts *c=ctx;c->a++;void *p=malloc(n);if(p)memset(p,0xff,n);return p;}
static void deallocate(void *p,void *ctx){Counts *c=ctx;c->f++;free(p);}
int main(int argc,char **argv){
 Counts c={0};
 if(av_configure_allocator(allocate,NULL,&c))return 1;
 if(!av_configure_allocator(allocate,deallocate,&c))return 2;
 av_init(argc,argv);
 if(av_configure_allocator(NULL,NULL,NULL))return 3;
 unsigned char *x=av_alloc(100);
 for(int i=0;i<100;i++)if(x[i]!=0)return 4;
 av_hold(av_owner(x));av_drop(av_owner(x));av_drop(av_owner(x));
 if(c.a!=1||c.f!=1||av_memory_live()!=0)return 5;
 av_u64s u=av_array_u64_overwrite(4);
 av_f64s f=av_array_f64_overwrite(4);
 for(int i=0;i<4;i++){if(u.data[i]!=0||f.data[i]!=0.0)return 6;u.data[i]=i;f.data[i]=i;}
 av_drop(av_owner(u.data));av_drop(av_owner(f.data));
 if(c.a!=3||c.f!=3||av_memory_live()!=0)return 7;
 char *text=av_text_overwrite(9);
 for(int i=0;i<=9;i++)if(text[i]!=0)return 8;
 memset(text,'x',9);
 if(strlen(text)!=9)return 9;
 av_drop(av_owner(text));
 if(c.a!=4||c.f!=4||av_memory_live()!=0)return 10;
 puts("custom allocator verified");return 0;
}''')
            subprocess.run([cc,'-std=c11','-I',str(ROOT/'runtime'),str(source),str(ROOT/'runtime/av_runtime.c'),'-o',str(exe),'-lm'],check=True,capture_output=True,timeout=60)
            result=subprocess.run([str(exe)],capture_output=True,text=True,timeout=10)
            self.assertEqual(result.returncode,0,result.stderr);self.assertEqual(result.stdout,'custom allocator verified\n')

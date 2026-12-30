"""Public compiler command line."""
import argparse, os, shlex, subprocess, sys, tempfile
from pathlib import Path
from .compiler import VERSION, Parser, CompileError, generate, build_shared, native_flags, lex, host_target
from .general import GeneralParser, generate_general
from .modules import load_project
ROOT=Path(__file__).resolve().parents[1]
def main(argv=None):
    cli=argparse.ArgumentParser(description='Aevrix native compiler')
    cli.add_argument('--version',action='version',version=VERSION)
    sub=cli.add_subparsers(dest='command',required=True)
    for name in ('check','emit','build'):
        p=sub.add_parser(name); p.add_argument('source',type=Path)
        if name!='check': p.add_argument('-o','--out',type=Path,required=True)
        if name=='emit': p.add_argument('--fast-math',action='store_true',help='emit relaxed parallel floating reduction paths')
        if name=='build':
            p.add_argument('--cc',default=None,help='compiler command; otherwise CC or system compiler')
            p.add_argument('--target',choices=('host','linux','windows','macos','freebsd','openbsd','netbsd','dragonfly','illumos','android'),default='host',help='OS ABI of compiler output')
            p.add_argument('--native',action='store_true')
            p.add_argument('--fast-math',action='store_true',help='allow non-strict floating-point optimization')
            p.add_argument('--release',action='store_true',help='host CPU tuning and up to four workers')
            p.add_argument('--lto',action='store_true',help='link-time optimization (requires supported compiler/linker)')
            p.add_argument('--sanitize',action='store_true',help='address and undefined-behavior checks; GCC/Clang')
            p.add_argument('--ubsan',action='store_true',help='undefined-behavior checks without AddressSanitizer')
        p.add_argument('--threads',type=int,default=None,choices=range(1,33),metavar='N',help='parallel workers for large integer kernels')
        p.add_argument('--kernels',type=Path,action='append',default=[],help='attach a data-parallel kernel module to a general program')
    args=cli.parse_args(argv)
    try:
        extra_flags=[]
        if args.command=='build':
            host=host_target()
            args.target=host if args.target=='host' else args.target
            if args.target!=host and not (args.cc or os.environ.get('CC')): raise CompileError('cross compilation requires an explicit --cc or CC')
            args.cc=args.cc or os.environ.get('CC') or ('gcc' if host=='windows' else 'cc')
            if args.target!=host and (args.native or args.release): raise CompileError('host CPU tuning cannot be used for a different OS target')
            if args.release:
                if args.sanitize or args.ubsan: raise CompileError('--release and sanitizers are mutually exclusive')
                args.native=True
                if args.threads is None: args.threads=min(4,os.cpu_count() or 1)
            if args.lto: extra_flags+=['-flto']
            if args.sanitize: extra_flags+=['-O1','-g','-fno-omit-frame-pointer','-fsanitize=address,undefined']
            elif args.ubsan: extra_flags+=['-O1','-g','-fno-omit-frame-pointer','-fsanitize=undefined']
        if args.threads is None: args.threads=1
        project=load_project(args.source)
        kernel=project.kind=='kernel'
        kernel_projects=[load_project(p) for p in args.kernels]
        if any(p.kind!='kernel' for p in kernel_projects):raise CompileError('--kernels must contain kernel declarations')
        if kernel:
            if args.kernels: raise CompileError('--kernels is only valid for fn programs')
            kernels=Parser(tokens=project.tokens).parse(); code,header=generate(kernels,args.threads,getattr(args,"fast_math",False))
        else:
            from .general import attach_kernels
            parser=GeneralParser(tokens=project.tokens)
            extra,wrap=attach_kernels(parser,kernel_projects,args.threads,getattr(args,"fast_math",False))
            functions=parser.parse(); code=extra+generate_general(functions,True,wrap)
        if len(code.encode('utf-8'))>16*1024*1024:raise CompileError('generated C exceeds 16 MiB')
        if args.command=='check': print('OK'); return 0
        out=args.out.resolve()
        protected=set(project.files)
        for p in kernel_projects:protected.update(p.files)
        if out in protected: raise CompileError('output would overwrite source')
        if kernel and (out.with_suffix('.h')==out or out.with_suffix('.h') in protected):
            raise CompileError('header would overwrite source or output')
        out.parent.mkdir(parents=True,exist_ok=True)
        if args.command=='emit':
            out.write_text(code,encoding='utf-8')
        elif kernel:
            build_shared(code,out,args.cc,args.native,args.fast_math,args.threads,extra_flags,args.target)
        else:
            with tempfile.TemporaryDirectory(dir=out.parent) as tmp:
                tmp=Path(tmp); c=tmp/'main.c'; c.write_text(code,encoding='utf-8'); exe=tmp/('program.exe' if args.target=='windows' else 'program')
                cmd=shlex.split(args.cc)+native_flags(args.native,args.fast_math,args.threads,args.target)+extra_flags+['-I',str(ROOT/'runtime'),str(c),str(ROOT/'runtime/av_runtime.c'),str(ROOT/'runtime/av_db.c'),str(ROOT/'runtime/av_std.c'),str(ROOT/'runtime/av_json.c'),str(ROOT/'runtime/av_http.c'),'-lm','-o',str(exe)]
                if args.target in ('linux','android','illumos'): cmd+=['-ldl']
                subprocess.run(cmd,check=True)
                os.replace(exe,out)
        if kernel:
            out.with_suffix('.h').write_text(header,encoding='utf-8')
            print(out.with_suffix('.h'))
        print(out); return 0
    except (CompileError,OSError,subprocess.CalledProcessError,ValueError,RecursionError) as e:
        print(f'{args.source}: error: {e}',file=sys.stderr); return 1

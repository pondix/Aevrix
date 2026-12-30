"""Run an actual local Docker model service and Aevrix container. No paid endpoint."""
from pathlib import Path
import os,json,subprocess,sys,time,uuid
ROOT=Path(__file__).resolve().parents[1];sys.path.insert(0,str(ROOT))
from integration.run import digest
project='aevrix-qualification-'+uuid.uuid4().hex[:8]
env={**os.environ,'AEVRIX_UID':str(os.getuid()),'AEVRIX_GID':str(os.getgid()),'AEVRIX_AI_MODEL':'qwen2.5-coder:0.5b'}
base=['docker','compose','-p',project,'--profile','developer']
def run(args,timeout=600):
    return subprocess.check_output(base+args,cwd=ROOT,env=env,text=True,timeout=timeout)
receipt={'version':'1.0.0','source_sha256':digest(),'ci_run_id':os.environ.get('GITHUB_RUN_ID',''),'ci_commit':os.environ.get('GITHUB_SHA',''),'docker':'not_run','ai_chat':'not_run','ai_embeddings':'not_run'}
work=ROOT/'work';work.mkdir(exist_ok=True);name='ga-'+uuid.uuid4().hex[:8];src=work/(name+'.aev');exe=work/name
try:
    run(['up','-d','ollama'])
    ready=False
    for _ in range(60):
        try:run(['exec','-T','ollama','ollama','list'],15);ready=True;break
        except (subprocess.CalledProcessError,subprocess.TimeoutExpired):time.sleep(2)
    if not ready:raise RuntimeError('Ollama not ready')
    for model in ('qwen2.5-coder:0.5b','all-minilm'):run(['exec','-T','ollama','ollama','pull',model],900)
    run(['build','aevrix'])
    src.write_text('fn main()->void{let response=ollama_chat("http://ollama:11434/api/chat","qwen2.5-coder:0.5b","State the word hello.",120000);print(length(response)>0);let embedding=ollama_embed("http://ollama:11434/api/embed","all-minilm","hello",120000);print(size_f64(embedding)>0);}')
    run(['run','--rm','aevrix','build',src.name,'-o',name,'--release'])
    output=run(['run','--rm','--entrypoint','./'+name,'aevrix'],240).strip().splitlines()
    if output!=['true','true']:raise RuntimeError('Live model smoke returned unexpected status')
    receipt.update(docker='passed',ai_chat='passed',ai_embeddings='passed')
finally:
    try:run(['down','-v','--remove-orphans'],120)
    finally:
        src.unlink(missing_ok=True);exe.unlink(missing_ok=True)
        target=ROOT/'build/docker-ai-evidence.json';target.parent.mkdir(exist_ok=True);target.write_text(json.dumps(receipt,indent=2)+'\n')

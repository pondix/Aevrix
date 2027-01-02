#!/usr/bin/env python3
"""Verify repository Markdown and tutorial source consistency without website assets."""
import re
from pathlib import Path
from docs.example_catalog import GROUPS, snippets, commands
from docs.wiki_handbook import generate as check_handbook
ROOT=Path(__file__).resolve().parent
def check_links(path, wiki=False):
    # Generic calls such as twice[u64](21) are code, not Markdown links.
    prose=re.sub(r'^```[^\n]*\n.*?^```[ \t]*$', '', path.read_text(), flags=re.M|re.S)
    prose=re.sub(r'`[^`\n]*`', '', prose)
    for ref in re.findall(r'\]\(([^)]+)\)', prose):
        if ref.startswith(('http://','https://','#','mailto:')):continue
        rel=ref.split('#',1)[0]
        if wiki and not Path(rel).suffix:rel+='.md'
        target=(path.parent/rel).resolve()
        assert ROOT in target.parents and target.exists(),(path,ref)
def main():
    check_links(ROOT/'docs/EXAMPLES.md')
    check_links(ROOT/'examples/README.md')
    check_handbook(check=True)
    wiki_dir=ROOT/'wiki'
    pages={p.stem for p in wiki_dir.glob('*.md') if not p.stem.startswith('_')}
    sidebar=(wiki_dir/'_Sidebar.md').read_text()
    home=(wiki_dir/'Home.md').read_text()
    assert pages == set(re.findall(r'\]\(([A-Za-z0-9-]+)\)', sidebar)), 'Wiki sidebar is incomplete'
    assert pages-{'Home'} <= set(re.findall(r'\]\(([A-Za-z0-9-]+)\)', home)), 'Wiki home is incomplete'
    for path in wiki_dir.glob('*.md'):check_links(path,wiki=True)
    count=0
    for _,_,page,rows in GROUPS:
        md=(ROOT/'docs/examples'/(page+'.md')).read_text()
        wiki=(ROOT/'wiki'/(page+'.md')).read_text()
        for t in rows:
            for path,code in snippets(t):
                assert f'```aevrix\n{code}\n```' in md and f'```aevrix\n{code}\n```' in wiki,(page,path)
            assert all(c in md and c in wiki for c in commands(t)),t['name']
            count+=1
    ref=(ROOT/'docs/LANGUAGE-REFERENCE.md').read_text()
    assert all(x in ref for x in ('Syntax reference','Compiler commands','Database connectors','Data-parallel kernels')), 'missing language reference sections'
    assert not (ROOT/'website').exists() and not (ROOT/'release/site-template').exists()
    print(f'Documentation verified: {count} tutorials, {len(pages)} linked Wiki chapters, source listings, commands and full language reference')
if __name__=='__main__':main()

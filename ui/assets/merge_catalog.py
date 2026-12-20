"""Merge the offline FPSLocker metadata with Switchbrew, retaining unambiguous builds."""
import json,re,sys
from collections import defaultdict
from pathlib import Path
root=Path(__file__).resolve().parent
local=json.loads(Path(sys.argv[1]).read_text(encoding='utf8'))
names=defaultdict(set)
builds=defaultdict(set)
for entry in local['entries']:
    tid=entry['title_id'].upper()
    if not re.fullmatch(r'(01|04)[A-F0-9]{14}',tid): continue
    title=entry['name'].strip()
    if not title: continue
    names[tid].add(title)
    bid=(entry.get('build_id') or '').upper()
    if re.fullmatch('[0-9A-F]{16}',bid) and int(bid,16): builds[bid].add(tid)
rows={tid:'    {0x%sULL, %s, false},'%(tid,json.dumps(next(iter(labels)),ensure_ascii=False))
      for tid,labels in names.items() if len(labels)==1}
for line in (root/'entries.inc').read_text(encoding='utf8').splitlines():
    match=re.search(r'0x([0-9A-F]{16})ULL',line)
    if match: rows[match[1]]=line
ids=[k for k,v in builds.items() if len(v)==1 and next(iter(v)) in rows]
for filename,lines in [('combined.inc',[rows[k] for k in sorted(rows)]),
                       ('builds.inc',['    {0x%sULL,0x%sULL},'%(b,next(iter(builds[b]))) for b in sorted(ids)])]:
    (root/filename).write_text('// Switchbrew and FPSLocker-Warehouse via supported-games.json\n'+'\n'.join(lines)+'\n',encoding='utf8')
    print(filename,len(lines))

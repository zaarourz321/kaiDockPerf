"""Generate an offline title lookup from Switchbrew. IDs are metadata only."""
from collections import defaultdict
from html.parser import HTMLParser
from pathlib import Path
import json
import re
import sys
from urllib.request import Request, urlopen

URL = "https://switchbrew.org/wiki/Switch_2:_Title_list/Games"
HERE = Path(__file__).resolve().parent

class Tables(HTMLParser):
    def __init__(self):
        super().__init__()
        self.kind = None
        self.table = False
        self.rows = []
        self.cells = []
        self.cell = None
        self.header = False
    def handle_starttag(self, tag, attrs):
        attrs = dict(attrs)
        if tag == 'table':
            self.table = 'wikitable' in attrs.get('class','').split()
            self.kind = None
        if not self.table: return
        if tag == 'tr':
            self.cells = []
            self.header = False
        elif tag in ('th','td'):
            self.cell = []
            self.header |= tag == 'th'
        elif tag == 'br' and self.cell is not None:
            self.cell.append(' ')
    def handle_data(self, text):
        if self.cell is not None:
            self.cell.append(text)
    def handle_endtag(self, tag):
        if tag == 'table':
            self.table = False
        if not self.table: return
        if tag in ('th','td') and self.cell is not None:
            self.cells.append(' '.join(''.join(self.cell).split()))
            self.cell = None
        if tag == 'tr' and len(self.cells)>=2:
            key,desc = self.cells[:2]
            if self.header:
                self.kind = {'ApplicationId':'application','Base ApplicationId':'edition_base'}.get(key)
            elif self.kind and re.fullmatch(r'[0-9a-fA-F]{16}', key):
                self.rows.append((key.upper(),self.kind,desc))

def generate(text):
    parser = Tables()
    parser.feed(text)
    rev = re.search(r'"wgRevisionId":(\d+)',text)
    if not rev: raise ValueError('No Switchbrew revision ID')
    groups=defaultdict(set)
    for key,kind,name in parser.rows:
        groups[key,kind].add(name)
    records=[]
    lines=[]
    for (key,kind),names in sorted(groups.items()):
        names = sorted(names - {''})
        record = dict(id=key,kind=kind,names=names)
        records.append(record)
        label = names[0] if len(names)==1 else ('Multiple titles listed' if names else 'Name unavailable')
        if len(label)>256 or any(ord(c)<32 for c in label):
            raise ValueError(key)
        lines.append('    {0x%sULL, %s, %s},' % (key,json.dumps(label,ensure_ascii=False),str(kind=='edition_base').lower()))
    check = {r['id']:r['names'] for r in records}
    if len(check)!=len(records) or len(check)<100:
        raise ValueError('unexpected table shape')
    for key,expected in [('040074A01BF12000','Donkey Kong Bananza'),('04007EF01F8AE000','Fire Emblem')]:
        if len(check.get(key,[]))!=1 or expected not in check[key][0]:
            raise ValueError('unexpected reference ID '+key)
    obj = dict(source=URL,revision=int(rev[1]),rows=len(parser.rows),titles=records)
    (HERE/'titles.json').write_text(json.dumps(obj,ensure_ascii=False,indent=2)+'\n',encoding='utf8')
    (HERE/'entries.inc').write_text('// Switchbrew contributors, revision '+rev[1]+'\n'+'\n'.join(lines)+'\n',encoding='utf8')
    print('Revision',rev[1],'source rows',len(parser.rows),'unique',len(check))
    for kind in ('application','edition_base'):
        part=[r for r in records if r['kind']==kind]
        print(kind,len(part),'unique names',sum(len(r['names'])==1 for r in part))
    print('Ambiguous or blank',[(k,v) for k,v in check.items() if len(v)!=1][:10])

if __name__=='__main__':
    if len(sys.argv)>1:
        html=Path(sys.argv[1]).read_text(encoding='utf8')
    else:
        with urlopen(Request(URL,headers={'User-Agent':'DockPerfUI/2.0 offline title importer'}),timeout=30) as page:
            html=page.read().decode('utf8')
    generate(html)

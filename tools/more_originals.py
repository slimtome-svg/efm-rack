from additional_banks import browser,root
import re
k='sidou-2.0.0'
names=re.findall(r'\.name = "([^"]+)"',(root/k/'app/live_setup.c').read_text())[:5]
assert names[-1]=='DICE'
browser(k,[('Factory sounds' if i<4 else 'Generator',s,i) for i,s in enumerate(names[:4])],False)
k='choppah-1.6'
br=[l.split(None,5)[5].strip() for l in (root/k/'breaks/breaks.txt').read_text().splitlines() if l.startswith('*')]
assert len(br)==8
browser(k,[('Patterns',f'Pattern {i+1:02}',i) for i in range(16)]+[('Breaks',n,16+i) for i,n in enumerate(br)],False)

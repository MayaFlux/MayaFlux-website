"""What a lesson says that it did not say on main, and what it no longer says.

usage, from the root of the site: words.py 05-a-picture-made-of-many
"""
import re,subprocess,sys
from collections import Counter
P='src/content/tutorials/sculpting-data/foundations/'
def lines(t):
    t=t.split('---\n',2)[2]
    t=re.sub(r'^export const [^\n]*\n(?:(?!^\];).*\n)*^\];$','',t,flags=re.M)
    t=re.sub(r'^import [^\n]* from [^\n]*$','',t,flags=re.M)
    t=re.sub(r'<figcaption>.*?</figcaption>|<p slot="by">.*?</p>','',t,flags=re.S)
    t=re.sub(r'title=\{"([^"]*)"\}[^>\n]*>',r'>\n\1\n',t)
    code=False; out=[]
    for l in t.split('\n'):
        if l.startswith('```'): code=not code
        if not code: l=re.sub(r'</?[A-Za-z][^>]*>','',l)
        l=re.sub(r'\s+','',l)
        if l and not re.fullmatch(r'/?>|```\w*|[<>/]*',l): out.append(l)
    return Counter(out)
for n in sys.argv[1:]:
    a=lines(subprocess.run(['git','show',f'main:{P}{n}.mdx'],capture_output=True,text=True,check=True).stdout); b=lines(open(P+n+'.mdx').read())
    print('=====',n,sum(a.values()),'lines on main,',sum(b.values()),'here'); [print('  GONE',v,k[:150]) for k,v in (a-b).items()]; [print('  NEW ',v,k[:150]) for k,v in (b-a).items()]

import concurrent.futures
import ipaddress
import json
import os
from pathlib import Path
import re
import socket
import subprocess
import sys
import time
from urllib.parse import urlsplit

base = Path(__file__).resolve().parents[1] / '.build' / 'diagnostics'
sites = {
    'ERP': 'https://erp.example.com/portal/',
    'Chandao': 'http://issues.example.com/',
    'Docs': 'https://doc.example.com/',
    'Modao': 'https://modao.cc/',
    'Apple': 'https://www.apple.com/library/test/success.html',
    'WeChat': 'https://weixin.qq.com/',
    'WeCom': 'https://work.weixin.qq.com/',
    'WPS': 'https://www.wps.cn/',
    'Bing': 'https://www.bing.com/',
    'Google': 'https://www.google.com/',
    'GoogleCDN': 'https://www.gstatic.com/generate_204',
    'YouTube': 'https://www.youtube.com/',
    'ChatGPT': 'https://chatgpt.com/',
}
apps = {'WeChat.app':'WeChat','企业微信.app':'WeCom','wpsoffice.app':'WPS',
        'WPS Office.app':'WPS','Mockitt.app':'Modao','墨刀AI.app':'ModaoAI',
        'ChatGPT.app':'ChatGPT','Codex.app':'Codex','Microsoft Edge.app':'Edge'}

def run(*cmd,timeout=8):
    return subprocess.run(cmd,text=True,capture_output=True,timeout=timeout)

def out(*cmd):
    return run(*cmd).stdout.strip()

def default():
    return next((x.split()[-1] for x in out('/sbin/route','-n','get','default').splitlines() if 'interface:' in x),'none')

def mounted():
    return '192.168.50.20/workfiles on /volumes/workfiles (' in out('/sbin/mount','-t','smbfs').lower()

def networks():
    devices={}
    for l in out('/sbin/ifconfig').splitlines():
        if l and not l[0].isspace():
            dev=l.split(':')[0]
        if l.strip().startswith('inet ') and dev.startswith(('en','bridge')):
            addr=l.split()[1]
            if not ipaddress.ip_address(addr).is_link_local:
                devices[dev]=addr
    return devices

def snapshot():
    table=[line.split() for line in out('/usr/sbin/netstat','-rn','-f','inet').splitlines()]
    return {'default':default(),'addresses':networks(),
            'defaults':[fields[3] for fields in table if len(fields)>=4 and fields[0]=='default'],
            'wifi_host_routes':sum(len(f)>=4 and f[3]=='en0' and 'I' not in f[2] and 'H' in f[2] and 'S' in f[2] for f in table),
            'dns':list(dict.fromkeys(l.strip().split()[-1] for l in out('/usr/sbin/scutil','--dns').splitlines() if 'nameserver[' in l)),
            'smb':mounted()}

def clients():
    pids={}
    for l in out('/bin/ps','-axo','pid=,uid=,comm=').splitlines():
        row=l.split(None,2)
        if len(row)==3 and row[1]=='501' and row[2].startswith('/Applications/'):
            app=apps.get(row[2].split('/')[2])
            if app:pids[row[0]]=app
    data={k:{} for k in set(pids.values())}
    if pids:
        for l in out('/usr/sbin/lsof','-nP','-a','-p',','.join(pids),'-i4TCP','-sTCP:ESTABLISHED','-Fpn').splitlines():
            if l.startswith('p'):app=pids.get(l[1:])
            if l.startswith('n') and '->' in l and app:
                src,remote=[x.rsplit(':',1)[0] for x in l[1:].split('->')]
                if ipaddress.ip_address(remote).is_global:
                    data[app][src]=data[app].get(src,0)+1
    return data

def fetch(name):
    url=sites[name]
    try:
        p=run('/usr/bin/curl','-q','-sS','--proto','=http,https','--proto-redir','=http,https',
              '-L','--max-redirs','5','--connect-timeout','4','--max-time','8',
              '--output','/dev/null','--write-out','%{http_code}|%{local_ip}|%{time_namelookup}|%{time_total}|%{size_download}|%{remote_ip}',url,timeout=10)
        code,src,dns,elapsed,size,dst=p.stdout.split('|')
        return {'code':int(code),'source':src,'ip':dst,'rc':p.returncode,'seconds':float(elapsed),'bytes':int(size),'error':p.stderr.splitlines()[-1][:120] if p.stderr else ''}
    except Exception as e:
        return {'code':0,'source':'','rc':-1,'error':type(e).__name__}

def measure(mode,retry=True):
    if not re.fullmatch(r'[a-zA-Z0-9_-]+',mode):
        raise ValueError('报告名仅支持字母、数字、下划线和短横线')
    base.mkdir(parents=True, exist_ok=True)
    result={'when':time.strftime('%F %T'),'start':snapshot()}
    print(mode,result['start'],flush=True)
    with concurrent.futures.ThreadPoolExecutor(13) as pool:
        tests=dict(zip(sites,pool.map(fetch,sites)))
        bad=[k for k,v in tests.items() if v['rc']!=0 or v['code']>=500]
        if bad and retry:
            result['initial_failures']={k:tests[k] for k in bad}
            tests.update(zip(bad,pool.map(fetch,bad)))
    result['web']=tests
    result['clients']=clients()
    result['end']=snapshot()
    print('Web',[(k,v['code'],v['source'],v['rc']) for k,v in tests.items()],flush=True)
    print('Apps',result['clients'],flush=True)
    print('Failures',[(k,v['error']) for k,v in tests.items() if v['rc']],flush=True)
    (base/(mode+'.json')).write_text(json.dumps(result,ensure_ascii=False,indent=2))
    return result

if __name__=='__main__':
    measure(sys.argv[1] if len(sys.argv)>1 else 'current')

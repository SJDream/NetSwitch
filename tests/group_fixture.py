"""Grouped version of the built-in rules for offline migration and route simulations."""
from base64 import b64encode

def group(identifier, name, hosts=(), network='wifi', enabled=True, icon='folder'):
    label=b64encode(name.encode()).decode()
    return (f'group {identifier} {network} {int(enabled)} {icon} {label}\n'
            + ''.join(f'host {host}\n' for host in hosts))

def grouped(initial, disabled=()):
    rows=initial.splitlines()
    result=rows[0].replace('v1','v2')+'\n'
    for key,name,icon in [('site','常用网站','globe'),('studio','墨刀','square.on.square'),
                          ('ai','墨刀 AI','sparkles'),('default','默认网络','arrow.triangle.branch')]:
        hosts=[s.split()[1] for s in rows if s.startswith(key+' ')]
        result+=group(key,name,hosts,'default' if key=='default' else 'wifi',key not in disabled,icon)
    return result

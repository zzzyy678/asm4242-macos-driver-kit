"""Decode the fixed 0.3.4 IORegistry sample. No I/O, addresses or descriptors.
Positions are observed modulo queue size. The steps are lower bounds, never bytes.
"""
import struct
ROW=struct.Struct('<62Q')
HEADER='version tick ns selected multiple skipped'.split()
FIELDS=('hop epoch tick ns samples size options asked initial cp deviceSteps deviceWraps postSteps postWraps '
        'prepared retired retiredSteps retiredWraps room waiting done unposted '
        'deviceSince deviceLongest softwareSince softwareLongest prepareSince prepareLongest').split()
CHANNELS=(1<<42)-1
CONTROL=(1<<21)|1
def require(ok,label):
    if not ok:raise ValueError(label)
def decode(raw):
    require(type(raw)==bytes and len(raw)==ROW.size,'length')
    words=ROW.unpack(raw)
    result=dict(zip(HEADER,words))
    ver,tick,ns,mask,multi,skipped=words[:6]
    require(ver==0x03400001 and tick and ns and mask<=CHANNELS and multi<=tick and skipped<=tick*40,'header')
    for rx,d in enumerate(('tx','rx')):
        pos=6+rx*28
        v=dict(zip(FIELDS,words[pos:pos+28]))
        selected=(mask>>(21*rx))&0x1ffffe
        if selected&(selected-1):require(multi,'multiple')
        if not v['tick']:
            require(not any(v.values()),'empty')
            result[d]=None
            continue
        require(1<=v['hop']<=20 and 0<v['epoch']<1<<32,'identity')
        require(0<v['samples']<=v['tick']<=tick and 0<v['ns']<=ns,'time')
        v['current']=tick==v['tick']
        if v['current']:
            require(v['ns']==ns and selected==1<<v['hop'],'current')
        size=v['size']
        n=v['depth']=size&0xffff
        require(2<=n<=4096 and size<(1<<(28 if rx else 16)),'depth')
        require(all(0x80000000<=v[key]<0xffffffff for key in ['options','asked']),'options')
        v['e2e']=bool(v['options']&(1<<28))
        v['askedE2E']=bool(v['asked']&(1<<28))
        if rx:
            v['pair']=(v['options']>>12)&127
            v['askedPair']=(v['asked']>>12)&127
            v['bufferSizeField']=size>>16
        def split(cp):
            hi,lo=cp>>16,cp&65535
            require(max(hi,lo)<n,'indexes')
            return (hi,lo) if rx else (lo,hi)
        initial=split(v['initial'])
        hw,post=split(v['cp'])
        v['device']=hw
        v['posted']=post
        for k,first,last in [('device',initial[0],hw),('post',initial[1],post),('retired',None,v['retired'])]:
            steps,wraps=v[k+'Steps'],v[k+'Wraps']
            require(wraps<v['samples'] and steps<=(v['samples']-1)*(n-1),'motion')
            origin=last+n*wraps-steps
            require(0<=origin<n and (first is None or first==origin),'wrap')
        if rx:
            require(not any(v[k] for k in ('prepared','retired','retiredSteps','retiredWraps','waiting','done',
                                            'unposted','deviceLongest','softwareLongest')),'rx only')
            require(v['room']==(post-hw)%n,'rx capacity')
            pending=[False,False,not v['room']]
        else:
            require(v['retired']<n and v['prepared']<n,'head')
            counts=[(post-hw)%n,(hw-v['retired'])%n,(v['prepared']-post)%n]
            require(counts==[v[k] for k in ['waiting','done','unposted']] and sum(counts)+v['room']==n-1,'tx capacity')
            pending=list(map(bool,counts))
        for k,active in zip(('device','software','prepare'),pending):
            since,maximum=v[k+'Since'],v[k+'Longest']
            require(active==bool(since) and since<=v['ns'] and maximum<=v['ns'],'watch')
            duration=v['ns']-since if since else 0
            require(duration<=maximum and (v['samples']>1 or not maximum),'duration')
            v[k+'Age']=duration
        result[d]=v
    return result
def compare(a,b):
    """Compare adjacent observations in one boot. Never merge separate lifetimes."""
    require(a['tick']<=b['tick'] and a['ns']<=b['ns'] and a['multiple']<=b['multiple'] and
            a['skipped']<=b['skipped'],'backwards')
    if a['tick']==b['tick']:require(a==b,'same poll')
    result=dict(ticks=b['tick']-a['tick'],ns=b['ns']-a['ns'])
    for k in ('tx','rx'):
        x,y=a[k],b[k]
        result[k]=None
        if not x or not y or not x['current'] or not y['current']:continue
        if any(x[q]!=y[q] for q in ('hop','epoch','size')):continue
        require(x['initial']==y['initial'],'initial changed')
        diffs={q:y[q]-x[q] for q in ['samples','deviceSteps','postSteps','retiredSteps','deviceWraps','postWraps','retiredWraps']}
        require(min(diffs.values())>=0 and diffs['samples']<=result['ticks'],'increments')
        for p,c in [('device','device'),('post','posted'),('retired','retired')]:
            require(diffs[p+'Steps']==y[c]-x[c]+x['depth']*diffs[p+'Wraps'] and
                    diffs[p+'Steps']<=diffs['samples']*(x['depth']-1),'cursor')
        result[k]=diffs
    return result
def status(p,active=False):
    """Validate a single full controller record. Stale data is evidence, never readiness."""
    require(not p.get('ASM034FlowLost',0),'publication failed')
    f=decode(p.get('ASM034Flow'))
    require(p['ASMPollTicks']==f['tick'],'torn report')
    if active:
        require(f['selected']==p['ASMPollWanted']==p['ASMPollRunning'],'mask')
        require((f['selected']&CONTROL)==CONTROL and all(f[k] and f[k]['current'] for k in ['tx','rx']),'inactive')
    return f

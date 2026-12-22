"""由 CH1=SCL、CH2=SDA 的示波器 CSV 解碼 I2C 並計算時序。用法：i2c_decode.py SCL.csv SDA.csv"""
import sys,csv
def load(p):
    t,v=[],[]
    for r in csv.reader(open(p,encoding='utf-8-sig')):
        try: a,b=float(r[0]),float(r[1])
        except (ValueError,IndexError): continue
        t.append(a);v.append(b)
    return t,v
def edges(t,v,lo=0.99,hi=2.31):
    """回傳 (方向, 穿越低門檻時間, 穿越高門檻時間)，以遲滯避免雜訊"""
    st=v[0]>1.65; out=[]
    X=lambda i,th:t[i-1]+(th-v[i-1])*(t[i]-t[i-1])/(v[i]-v[i-1])
    for i in range(1,len(v)):
        if not st and v[i]>=hi:
            j=i
            while j>1 and v[j-1]>=lo:j-=1
            out.append(('R',X(j,lo),X(i,hi)));st=True
        elif st and v[i]<=lo:
            j=i
            while j>1 and v[j-1]<=hi:j-=1
            out.append(('F',X(i,lo),X(j,hi)));st=False
    return out
if __name__=='__main__':
    t,c=load(sys.argv[1]);t2,d=load(sys.argv[2]);assert len(t)==len(t2)
    ec,ed=edges(t,c),edges(t2,d)
    print('dt',t[1]-t[0],'SCL edges',len(ec),'SDA edges',len(ed))
    mid=lambda e:(e[1]+e[2])/2
    lev=lambda tt,v,x:v[min(range(len(tt)),key=lambda i:abs(tt[i]-x))]>1.65
    ev=[]
    for e in ed:
        if lev(t,c,mid(e)) : ev.append((mid(e),'S' if e[0]=='F' else 'P'))
    r=[e for e in ec if e[0]=='R'];f=[e for e in ec if e[0]=='F']
    for e in r: ev.append((mid(e),'1' if lev(t2,d,mid(e)+2.5e-6) else '0'))
    ev.sort();s='';b=[]
    for x,k in ev:
        if k in'SP':
            s+=(' P' if k=='P' else(' S' if 'S' not in s else ' Sr')) ;b=[]
        else:
            b.append(k)
            if len(b)==9: s+=' %02X %s'%(int(''.join(b[:8]),2),'NA' if b[8]=='1' else 'A');b=[]
    print('decode',s.strip(),'| SCL rises',len(r),'leftover',b)
    if len(r)>1:
        per=[mid(b)-mid(a) for a,b in zip(r,r[1:])]
        hi=[]; lo=[]
        for e in r:
            n=[x for x in f if x[1]>e[2]]
            if n: hi.append(n[0][2]-e[2])          # 高於 2.31 V 的時間
        for e in f:
            n=[x for x in r if x[1]>e[1]]
            if n: lo.append(n[0][1]-e[1])          # 低於 0.99 V 的時間
        q=lambda n,a:print('%s us min %.3f max %.3f n=%d'%(n,min(a)*1e6,max(a)*1e6,len(a)))
        q('period',per);q('high',hi);q('low',lo)
        short=sorted(per)[:4];print('shortest periods',[round(x*1e6,3) for x in short])
    for n,E in(('SCL',ec),('SDA',ed)):
        for k in'RF':
            w=[abs(e[2]-e[1])*1e9 for e in E if e[0]==k]
            if w: print(n,k,'ns min %.0f max %.0f n=%d'%(min(w),max(w),len(w)))

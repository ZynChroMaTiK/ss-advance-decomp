"""Optional work-based loading progress; never part of compiled content.

Nested stages partition 0..10000 units of work, not estimated time. A stage
finishes only after its body succeeds. Cache hits may skip verified work.
"""
from contextlib import contextmanager
from contextvars import ContextVar
import time

ACTIVE=ContextVar('ssa_loading_progress',default=None)


@contextmanager
def scope(callback=None, *, work=None):
    state={'callback':callback,'work':work,'phase':None,'caption':'','time':0,'fraction':0,'sent':None}
    token=ACTIVE.set((state,0,10000))
    try:yield
    finally:ACTIVE.reset(token)


def _publish(state,phase,caption,fraction,complete=False):
    state['fraction']=max(state['fraction'],fraction)
    if state['callback'] is None and state['work'] is None:return
    now=time.monotonic()
    if state['phase']==phase and now-state['time']<.2 and not complete:return
    previous=state['caption'];sent=(caption,state['fraction'])
    state.update(phase=phase,time=now,caption=caption)
    if state['callback'] is not None and caption!=previous:
        try:state['callback'](caption)
        except OSError:pass
    if state['work'] is not None and sent!=state['sent']:
        state['sent']=sent
        try:state['work'](*sent)
        except OSError:pass # Optional presentation must not fail preparation.


def report(phase,current=None,total=None, *, start=0,end=10000):
    active=ACTIVE.get()
    if active is None:return
    state,lo,hi=active
    assert 0<=start<=end<=10000
    assert current is None or (total is not None and 0<=current<=total)
    denominator=1 if current is None else max(1,total)
    numerator=start*denominator+(0 if current is None else (end-start)*current)
    caption=phase if current is None else f'{phase} {current}/{total}'
    _publish(state,phase,caption,lo+(hi-lo)*numerator//(10000*denominator),current is not None and current==total)


@contextmanager
def stage(start,end):
    assert 0<=start<=end<=10000
    active=ACTIVE.get()
    if active is None:
        yield
        return
    state,lo,hi=active
    finish=lo+(hi-lo)*end//10000
    token=ACTIVE.set((state,lo+(hi-lo)*start//10000,finish))
    try:
        yield
        _publish(state,state['phase'],state['caption'],finish,finish==10000)
    finally:ACTIVE.reset(token)


def run(start,end,function,*args,**kwargs):
    with stage(start,end):return function(*args,**kwargs)


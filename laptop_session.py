"""Serial-owner scheduling logic, independent of display, file I/O and keyboard waits."""
import math
from queue import Empty
import time

HELP='A 0.2 = signed acceleration m/s2 | S 0.1 = steering radians (+left) | SD 10 = degrees | A 0 = speed hold | STOP = disarm | QUIT = save/exit'

def parse_command(line):
    line=line.strip().upper()
    if line in ('STOP','QUIT','HELP','STATUS'):return line,None
    for prefix in ('SD','A','S'):
        if line.startswith(prefix):
            try:value=float(line[len(prefix):].strip())
            except ValueError:raise ValueError(HELP)
            if not math.isfinite(value):raise ValueError('Use a finite number')
            if prefix=='SD':return 'S',math.radians(value)
            return prefix,value
    raise ValueError(HELP)

def refresh_due(started,finished,period=.02):
    # Include response time in the period. Never add a full wait after a reply.
    # If the transaction used the period, renew again at the next service pass.
    return max(started+period,finished)

class SessionPump:
    def __init__(self,link,commands,emit,clock=time.monotonic):
        self.link=link;self.commands=commands;self.emit=emit;self.clock=clock
        self.next_refresh=0.;self.pending=False;self.pending_since=0.;self.next_arm=0.
        self.last_diag=clock();self.last_diag_stamp=None;self.quit=False
    def message(self,text):self.emit(dict(type='message',text=text))
    def renew(self):
        start=self.clock();self.link.refresh();finished=self.clock()
        self.next_refresh=refresh_due(start,finished);self.pending=False
        self.emit(dict(type='host_refresh',duration_ms=(finished-start)*1000))
    def step(self):
        self.link.poll();now=self.clock();d=self.link.diagnostic
        if d and d['report_us']!=self.last_diag_stamp:self.last_diag=now;self.last_diag_stamp=d['report_us']
        if now-self.last_diag>(.5 if d else 3):raise TimeoutError('No fresh integrated diagnostics. Check firmware and COM3.')
        try:line=self.commands.get_nowait()
        except Empty:line=None
        if line is not None:
            try:
                action,value=parse_command(line)
                if action=='QUIT':self.quit=True;return
                if action=='HELP':self.message(HELP)
                elif action=='STOP':
                    self.link.stop();self.pending=False;self.link.acceleration=self.link.steering=0.
                    self.message('Stopped: neutral, servo pulses disabled.')
                elif action=='A':self.link.set_acceleration(value);self.pending=True;self.pending_since=now
                elif action=='S':self.link.set_steering(value);self.pending=True;self.pending_since=now
                self.emit(dict(type='operator',command=line))
            except ValueError as error:self.message(str(error))
        if self.pending and self.link.session is None:
            if now-self.pending_since>10:self.pending=False;self.message('Start cancelled: fresh sensors and stationary neutral not ready.')
            elif now>=self.next_arm and now-self.pending_since>=2.0 and d:
                try:
                    self.link.arm();self.renew();self.message('Commands active. STOP disarms.')
                except RuntimeError as error:
                    self.link.session=None;self.next_arm=self.clock()+.25
                    if 'not_ready' not in str(error):
                        if getattr(self.link,'auto_stop_on_exit',True):raise
                        self.pending=False;self.message(str(error)+'; no automatic stop was sent.')
        elif self.link.session is not None and (self.pending or (getattr(self.link,'command_refresh_required',True) and now>=self.next_refresh)):
            try:self.renew()
            except RuntimeError as error:
                if getattr(self.link,'auto_stop_on_exit',True):raise
                self.pending=False;self.link.session=None
                self.message(str(error)+'; existing ESP outputs remain active. Enter STOP or reconnect with an explicit command.')


def finish_link(link):
    """Manual mode must never synthesize STOP on disconnect, error or exit."""
    if link is not None and getattr(link,'auto_stop_on_exit',True):link.stop()

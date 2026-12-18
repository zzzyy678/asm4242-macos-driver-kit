import unittest
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
from dual_status import sample, report, DATA, CONTROL


def record(step, single=False, e2e=True):
    tick,ns = 100+step,1000000000*(step+1)
    points = []
    mask = 0
    for index,hop in enumerate((3,11,9,14)):
        if single and index in (1,3):
            points.extend([0]*28)
            continue
        mask |= 1 << (hop + 21*(index//2))
        target = (0,0,11 if not single else 3,3)[index]
        flags = 0x90000000 | target << 12 if e2e else 0x80000000
        points.extend([hop,2,tick,ns,tick,4096,flags,flags,0,0,0,0,0,0,0,0,0,0,
                       4095 if index<2 else 0,0,0,0,0,0,0,0,ns if index>=2 else 0,0])
    return [0x04700001,tick,ns,mask|CONTROL,mask,0,mask if e2e else 0,0]+points


def read(x):
    return sample(dict(ASM047Flows=DATA.pack(*x), ASMPollStage='polling',ASMPollPhase=7,
                       ASMPollTicks=x[1],ASMPollWanted=x[3], ASMPollRunning=x[3],ASM035TimerLost=0,
                       **{'ASMPoll'+k:0 for k in ('Fault','Invalid','Denied','Rejected','Stalled','Nested')}))


class DualStatus(unittest.TestCase):
    def test_distinct(self):
        for single in (False,True):
            for e2e in (False,True):
                result=report(read(record(0,single,e2e)),read(record(1,single,e2e)))
                self.assertEqual(len(result['rings']),2 if single else 4)
                self.assertEqual(result['tx_to_rx'],({3:9} if single else {11:9,3:14}) if e2e else {})

    def test_reject(self):
        for index in (0,1,2,3,4,5,6,7,8,10,15,36,66,99):
            raw=record(1)
            raw[index]^=1
            with self.assertRaises(ValueError,msg=str(index)):
                read(raw)

    def test_changes(self):
        other=record(1)
        other[9]+=1
        for changed in (other,record(1,True),record(0),record(1,False,False)):
            with self.assertRaises(ValueError):
                report(read(record(0)),read(changed))


if __name__=='__main__':
    unittest.main()

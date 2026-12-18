"""XH00-only correction for a moving AMD chipset bus, no port data edits."""
from pathlib import Path
import hashlib,plistlib
if not __debug__: raise RuntimeError
OLD='00ea8580b0791074d6fd2e2b923d2db42d2bc28d44ad269d1e1561fee3d0eb67'
ACPI='IOACPIPlane:/_SB/PCI0@0/GPP7@20001/UP00@0/DP60@c0000/XH00@0'
key='MacPro7,1-XH00'
def digest(raw):return hashlib.sha256(raw).hexdigest()
def fix(raw):
    assert digest(raw)==OLD
    old=b'<key>pcidebug</key>\n\t\t\t\t\t<string>111:0:0</string>'
    new=b'<key>acpi-path</key>\n\t\t\t\t\t<string>'+ACPI.encode()+b'</string>'
    assert raw.count(old)==1 and new not in raw
    data=raw.replace(old,new)
    assert data.replace(new,old)==raw
    x=plistlib.loads(raw)
    p=x['IOKitPersonalities'][key]
    assert p['IOParentMatch']['IOPropertyMatch']=={'pcidebug':'111:0:0'}
    ports=p['IOProviderMergeProperties']['ports']
    assert len(ports)==18 and ports['HS07']['UsbConnector']==255 and ports['HS07']['port']==bytes([13,0,0,0])
    p['IOParentMatch']['IOPropertyMatch']={'acpi-path':ACPI}
    assert plistlib.loads(data)==x
    return data

if __name__=='__main__':
    import argparse
    parser=argparse.ArgumentParser(description='Transform a copy of the exact reference XH00 plist in a local workspace.')
    parser.add_argument('input',type=Path)
    parser.add_argument('output',type=Path)
    args=parser.parse_args()
    new=fix(args.input.read_bytes())
    assert digest(new)=='8ec1127583ae92244e04398a6fe613e45bc81b3d66a1050fd1784fb2b52fa5d7'
    with args.output.open('xb') as f:
        f.write(new)
    print('New copy',digest(new))

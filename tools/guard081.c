// Temporary USB enclosure mount filter. No USB transfers,
// permanent rules, unmounts, forced ejects or raw device opens.
#include <CoreFoundation/CoreFoundation.h>
#include <DiskArbitration/DiskArbitration.h>
#include <IOKit/IOKitLib.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <assert.h>
static int number(io_registry_entry_t n,CFStringRef k){
    CFTypeRef o=IORegistryEntryCreateCFProperty(n,k,NULL,0);
    int v=-1;
    if(o && CFGetTypeID(o)==CFNumberGetTypeID())CFNumberGetValue(o,kCFNumberIntType,&v);
    if(o)CFRelease(o);
    return v;
}
static int vendor, product;
static int onlyBox(int usb,int v,int p){
    return usb && v==vendor && p==product;
}
static int fallback(io_registry_entry_t n){
    for(int i=0;n && i<32;i++){
        if(IOObjectConformsTo(n,"IOUSBHostDevice")){
            int ok=onlyBox(1,number(n,CFSTR("idVendor")),number(n,CFSTR("idProduct")));
            IOObjectRelease(n);
            return ok;
        }
        io_registry_entry_t next=0;
        kern_return_t rc=IORegistryEntryGetParentEntry(n,kIOServicePlane,&next);
        IOObjectRelease(n);
        if(rc!=KERN_SUCCESS)return 0;
        n=next;
    }
    if(n)IOObjectRelease(n);
    return 0;
}
static DADissenterRef approve(DADiskRef disk,void *ctx){
    (void)ctx;
    if(!fallback(DADiskCopyIOMedia(disk)))return NULL;
    DADissenterRef deny=DADissenterCreate(NULL,kDAReturnNotPermitted,CFSTR("USB enclosure mount filter"));
    printf("USB enclosure mount veto %s\n",deny?"issued":"failed");
    return deny;
}
static int ready=0;
static void appeared(DADiskRef d,void *ctx){
    (void)d;(void)ctx;
    if(!ready){ready=1;puts("Disk Arbitration active");}
}
int main(int argc,char **argv){
    setbuf(stdout,NULL);
    if(argc==2 && !strcmp(argv[1],"filter")){
        vendor=0xf002;
        product=0xf003;
        for(int i=0;i<=65535;i++){
            assert(onlyBox(1,i,product)==(i==vendor));
            assert(onlyBox(1,vendor,i)==(i==product));
            assert(!onlyBox(0,vendor,i));
        }
        puts("filter tests passed");
        return 0;
    }
    if(argc!=3 || strcmp(argv[1],"--usb") || strlen(argv[2])!=9 || argv[2][4]!=':' ||
       strspn(argv[2],"0123456789abcdefABCDEF")!=4 ||
       strspn(argv[2]+5,"0123456789abcdefABCDEF")!=4){
        fputs("Usage: guard081 filter | guard081 --usb VVVV:PPPP\n",stderr);
        return 2;
    }
    vendor=(int)strtol(argv[2],NULL,16);
    product=(int)strtol(argv[2]+5,NULL,16);
    if(!vendor || !product || vendor==0xffff || product==0xffff)return 2;
    DASessionRef s=DASessionCreate(NULL);
    if(!s)return 2;
    DARegisterDiskMountApprovalCallback(s,NULL,approve,NULL);
    DARegisterDiskAppearedCallback(s,NULL,appeared,NULL);
    DASessionScheduleWithRunLoop(s,CFRunLoopGetCurrent(),kCFRunLoopDefaultMode);
    CFAbsoluteTime start=CFAbsoluteTimeGetCurrent();
    while(CFAbsoluteTimeGetCurrent()-start<240 && access("finish",F_OK)!=0){
        CFRunLoopRunInMode(kCFRunLoopDefaultMode,0.5,false);
        if(!ready && CFAbsoluteTimeGetCurrent()-start>6)break;
    }
    DASessionUnscheduleFromRunLoop(s,CFRunLoopGetCurrent(),kCFRunLoopDefaultMode);
    CFRelease(s);puts("temporary session closed");
    return !ready;
}

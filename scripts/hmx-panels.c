// Build with -I pointing at NativeMetal objc/NativeAdrenoMetalV2.
#include "HmxPacked.h"
// Run against an isolated skel using the same RPC and pinned DMA path as Metal.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <dlfcn.h>
#include "../package/BaldurHTP/bh.h"
typedef struct { void *pv; size_t len; } Arg;
static int (*invoke)(uint64_t,uint32_t,void*);
static void *(*alloc_dma)(int,uint32_t,int);
static void (*free_dma)(void *);
static uint64_t handle;


static int run_case(U m,U n,U k,int local) {
    U nx=m*k,nw=n*k,ny=m*n;
    H *a=local?malloc(nx*2):alloc_dma(25,0,nx*2);
    H *w=local?malloc(nw*2):alloc_dma(25,0,nw*2);
    H *y=local?malloc(ny*2):alloc_dma(25,0,ny*2);
    H *b=malloc(nw*2);
    float *ref=calloc(ny,sizeof(float));
    uint16_t *snapshot=malloc(nw*2);
    int rc=1;
    if(!a||!b||!w||!y||!ref||!snapshot) goto done;
    U seed=777;
    for(U i=0;i<nx+nw;i++) {
        seed=1664525*seed+1013904223;
        H v=((int)(seed>>29)-4)*0.125f;
        if(i<nx)a[i]=v;else b[i-nx]=v;
    }
    for(U i=0;i<m;i++) for(U z=0;z<k;z++)
        for(U j=0;j<n;j++) ref[i*n+j]+=(float)a[i*k+z]*(float)b[z*n+j];
    NMHmxKey key={0};
    Op op={.op=MM,.m=m,.n=n,.k=k};
    Arg args[]={{&op,sizeof(op)},{a,2*nx},{w,2*nw},{y,2*ny}};
    for(int pass=0;pass<7;pass++) {
        if(pass==5) {
            b[nw-1]+=0.5f;
            for(U i=0;i<m;i++) ref[i*n+n-1]+=(float)a[i*k+k-1]*0.5f;
        }
        memset(y,0xff,ny*2);
        uint64_t t=clock_gettime_nsec_np(CLOCK_MONOTONIC);
        int hit=-1;
        if(!pass) {
            for(U j=0;j<n;j++)for(U z=0;z<k;z++)w[j*k+z]=b[z*n+j];
        } else {
            hit=nm_hmx_pack(&key,snapshot,(uint16_t *)w,(uint16_t *)b,n,k);
            if(hit!=(pass!=1 && pass!=5)) goto done;
        }
        uint64_t packed=clock_gettime_nsec_np(CLOCK_MONOTONIC);
        if(local) {
            for(U j=0;j<n;j++)for(U z=0;z<k;z++) {
                U off=pass?(j/32)*32*k+z/2*64+2*(j%32)+z%2:j*k+z;
                if(w[off]!=b[z*n+j]) goto done;
            }
            for(U i=0;i<ny;i++) y[i]=ref[i];
        } else if(invoke(handle,pass?0x0a030100:0x03030100,args)) {
            printf("invoke failed pass=%d\n",pass);
            goto done;
        }
        uint64_t end=clock_gettime_nsec_np(CLOCK_MONOTONIC);
        U bad=0,hash=0;
        for(U i=0;i<ny;i++) {
            if(y[i]!=(H)ref[i])bad++;
            hash=hash*31+((uint16_t *)y)[i];
        }
        printf("%ux%ux%u pass=%d hit=%d pack=%llu rpc=%llu hash=%08x bad=%u\n",
            m,n,k,pass,hit,(unsigned long long)((packed-t)/1000),
            (unsigned long long)((end-packed)/1000),hash,bad);
        if(bad)goto done;
    }
    rc=0;
done:
    if(local){free(a);free(w);free(y);}
    else {if(a)free_dma(a);if(w)free_dma(w);if(y)free_dma(y);}
    free(b);free(ref);free(snapshot);
    return rc;
}
static int parse_case(const char *s,int local) {
    U m,n,k;
    if(sscanf(s,"%ux%ux%u",&m,&n,&k)!=3 || !m || !n || !k ||
       m>2048 || n>2048 || k>1024 || m%32 || n%64 || k%64) return 1;
    return run_case(m,n,k,local);
}
int main(int argc,char **argv) {
    setbuf(stdout,NULL);
    if(getenv("LOCAL")) {
        for(int i=1;i<argc;++i)if(parse_case(argv[i],1))return 1;
        return 0;
    }
    void *dl = dlopen("./libcdsprpc.dylib",RTLD_NOW);
    if(!dl){fprintf(stderr,"%s\n",dlerror());return 1;}
    int (*control)(uint32_t,void*,uint32_t)=dlsym(dl,"remote_session_control");
    int (*open64)(const char*,uint64_t*)=dlsym(dl,"remote_handle64_open");
    int (*close64)(uint64_t)=dlsym(dl,"remote_handle64_close");
    void (*deinit)(void)=dlsym(dl,"rpcmem_deinit");
    invoke=dlsym(dl,"remote_handle64_invoke");
    alloc_dma=dlsym(dl,"rpcmem_alloc");free_dma=dlsym(dl,"rpcmem_free");
    int cfg[]={3,1},result[32]={0};
    if(!deinit||!control||!open64||!close64||!invoke||!alloc_dma||!free_dma||control(2,cfg,sizeof(cfg)))return 2;
    int rc=open64("file:///libbaldur_htp_skel.so?baldur_htp_skel_handle_invoke&_modver=1.0&_dom=cdsp",&handle);
    if(rc||!handle){deinit();fprintf(stderr,"open=%d\n",rc);return 3;}
    Arg arg={result,32};
    rc=invoke(handle,0x02000100,&arg);
    printf("caps=%d v=%d workers=%d\n",rc,result[1],result[3]);
    if(result[1]!=73)rc=1;
    U features=0;
    arg=(Arg){&features,sizeof(features)};
    if(rc || invoke(handle,0x05000100,&arg)||!(features&32)) rc=1;
    for(int i=1;i<argc&&!rc;++i) rc=parse_case(argv[i],0);
    uint64_t t=clock_gettime_nsec_np(CLOCK_MONOTONIC);
    int closed=close64(handle);
    printf("close=%d us=%llu\n",closed,(unsigned long long)((clock_gettime_nsec_np(CLOCK_MONOTONIC)-t)/1000));
    deinit();
    return rc||closed;
}

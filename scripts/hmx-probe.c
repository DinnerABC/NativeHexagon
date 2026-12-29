/* Run from an isolated directory containing the bridge and diagnostic skel. */
#include <stdio.h>
#include <stdint.h>
#include <dlfcn.h>
int main(void) {
    void *dl = dlopen("./libcdsprpc.dylib", RTLD_NOW);
    if (!dl) { fprintf(stderr, "%s\n", dlerror()); return 1; }
    int (*control)(uint32_t,void*,uint32_t) = dlsym(dl,"remote_session_control");
    int (*open64)(const char*,uint64_t*) = dlsym(dl,"remote_handle64_open");
    int (*invoke)(uint64_t,uint32_t,void*) = dlsym(dl,"remote_handle64_invoke");
    int (*close64)(uint64_t) = dlsym(dl,"remote_handle64_close");
    void (*deinit)(void) = dlsym(dl,"rpcmem_deinit");
    int cfg[] = {3,1}, result[] = {-1,-1};
    uint64_t handle = 0;
    if (!deinit || !control || !open64 || !invoke || !close64 || control(2,cfg,sizeof(cfg))) return 2;
    int rc = open64("file:///libbaldur_htp_skel.so?baldur_htp_skel_handle_invoke&_modver=1.0&_dom=cdsp", &handle);
    if (rc || !handle) { deinit(); fprintf(stderr,"open=%d\n",rc); return 3; }
    struct { void *pv; size_t len; } arg = {result,sizeof(result)};
    rc = invoke(handle,0x08000100,&arg);
    int closed = close64(handle);
    deinit();
    printf("invoke=%d try_lock=%d unlock=%d close=%d\n",rc,result[0],result[1],closed);
    return rc || closed || result[0] || result[1];
}

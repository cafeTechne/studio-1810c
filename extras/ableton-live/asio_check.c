/* Opens WineASIO the way a DAW does: create it, initialise it, read its channels and
 * buffer size. Prints the library file in use. Exit 0 = the driver works. */
#include <stdio.h>
#include <string.h>
#include <windows.h>
#include <objbase.h>
typedef struct IAsio IAsio;
typedef struct {
    HRESULT (WINAPI *QueryInterface)(IAsio *, REFIID, void **);
    ULONG (WINAPI *AddRef)(IAsio *);
    ULONG (WINAPI *Release)(IAsio *);
    LONG (WINAPI *Init)(IAsio *, void *);
    void (WINAPI *GetDriverName)(IAsio *, char *);
    LONG (WINAPI *GetDriverVersion)(IAsio *);
    void (WINAPI *GetErrorMessage)(IAsio *, char *);
    LONG (WINAPI *Start)(IAsio *);
    LONG (WINAPI *Stop)(IAsio *);
    LONG (WINAPI *GetChannels)(IAsio *, LONG *, LONG *);
    LONG (WINAPI *GetLatencies)(IAsio *, LONG *, LONG *);
    LONG (WINAPI *GetBufferSize)(IAsio *, LONG *, LONG *, LONG *, LONG *);
} IAsioVtbl;
struct IAsio { const IAsioVtbl *v; };
int main(void)
{
    static const GUID id = {0x48d0c522,0xbfcc,0x45cc,{0x8b,0x84,0x17,0xf2,0x5f,0x33,0xe6,0xe8}};
    IAsio *a = NULL; LONG in = 0, out = 0, mn = 0, mx = 0, pref = 0, gran = 0; char line[1024]; FILE *f; HRESULT hr;
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    hr = CoCreateInstance(&id, NULL, CLSCTX_INPROC_SERVER, &id, (void **)&a);
    if (hr != S_OK || !a) { printf("FAIL create 0x%08lx\n", (unsigned long)hr); return 1; }
    if ((f = fopen("/proc/self/maps", "r"))) {
        while (fgets(line, sizeof line, f)) if (strstr(line, "wineasio") && strstr(line, ".so")) { printf("LIB %s", strchr(line, '/')); break; }
        fclose(f);
    }
    if (!a->v->Init(a, NULL)) { puts("FAIL init"); a->v->Release(a); return 2; }
    if (a->v->GetChannels(a, &in, &out) || in < 1 || out < 1) { puts("FAIL channels"); a->v->Release(a); return 3; }
    if (a->v->GetBufferSize(a, &mn, &mx, &pref, &gran)) { puts("FAIL buffer"); a->v->Release(a); return 4; }
    printf("OK in=%ld out=%ld buffer=%ld\n", (long)in, (long)out, (long)pref);
    fflush(stdout);
    a->v->Release(a);
    return 0;
}

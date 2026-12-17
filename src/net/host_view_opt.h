#ifndef COOP_HOST_VIEW_OPT_H
#define COOP_HOST_VIEW_OPT_H
#include <stddef.h>
/* A key-2 local diagnostic is NOT authorization to share or request it.
   Primary session stays available if the new role-specific opt-in is absent
   or malformed. size excludes NUL as in GetPrivateProfileStringW. */
static inline int CoopHostViewConsent(int visual,int local_joe,const wchar_t *value,size_t size) {
    return visual==1 && local_joe==1 && size==1 && value && value[0]==L'1' && !value[1];
}
#endif

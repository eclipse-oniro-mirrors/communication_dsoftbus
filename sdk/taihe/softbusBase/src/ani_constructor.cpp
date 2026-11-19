#include "ohos.distributed.softbusBase.ani.hpp"
#include "softbus_callback_info.h"

#if __has_include(<ani.h>)
#include <ani.h>
#elif __has_include(<ani/ani.h>)
#include <ani/ani.h>
#else
#error "ani.h not found. Please ensure the Ani SDK is correctly installed."
#endif

namespace OHOS {
namespace DistributedSchedule {
namespace {
ani_vm *g_ani_vm = nullptr;
}

void *GetAniVm() { return g_ani_vm; }
void SetAniVm(void *vm) { g_ani_vm = static_cast<ani_vm *>(vm); }
}
}

ANI_EXPORT ani_status ANI_Constructor(ani_vm *vm, uint32_t *result) {
    OHOS::DistributedSchedule::SetAniVm(vm);
    ani_env *env;
    if (ANI_OK != vm->GetEnv(ANI_VERSION_1, &env)) {
        return ANI_ERROR;
    }
    ani_status status = ANI_OK;
    if (ANI_OK != ohos::distributed::softbusBase::ANIRegister(env)) {
        status = ANI_ERROR;
    }
    *result = ANI_VERSION_1;
    return status;
}

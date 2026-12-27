#include <DP8382x/Fiber.h>

static_assert(!DP8382x::FiberSettings{}.faultOwned && !DP8382x::FiberSettings{}.driveOwned &&
              !DP8382x::FiberSettings{}.sdPolarityOwned, "Default fiber settings own no controls");

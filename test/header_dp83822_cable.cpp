#include <DP8382x/Dp83822Cable.h>

static_assert(DP8382x::Dp83822CableSnapshot{}.validMask == 0,
              "A new DP83822 cable snapshot has no valid TDR words");

// SNLS505H IF/HF optical owner routes.
FEATURE(FIBER_MEDIUM, "fiber medium", 0, 0, CACHED, "", "Copy last CR2 medium observation")
FEATURE(FIBER_STRAPS, "fiber straps", 0, 0, CACHED, "", "Copy boot selection and SD strap evidence")
FEATURE(FIBER_SAMPLE, "fiber sample", 0, 0, CACHED, "", "Copy the last explicit refresh and both BMSR samples")
FEATURE(FIBER_REFRESH, "fiber refresh", 1, 1, RESET, "<wait-us>", "Digital restart, bounded wait and two BMSR reads")

// The four-grade interrupt fixture supplies a single controller hold per
// batch and literal DP83822 strap/identity words. All checks run offline.
InterfaceSettings clockProfile(MacInterface mode) {
  InterfaceSettings settings;
  settings.interface = mode;
  settings.referenceClockMHz = 25;
  settings.maintenanceAdmitted = settings.macStopped = settings.pinsAvailable = true;
  settings.referenceClockStable = settings.managementClockAvailable = settings.clockChangeApproved = true;
  return settings;
}

void initializeClockBoard(Driver& driver, Controller& bus, uint16_t ownedMask = 0, uint16_t ownedValue = 0,
                          bool follower = false) {
  auto config = bus.config();
  if (p22Interface == MacInterface::RMII) {
    config.rmiiClock = follower ? RmiiClock::FOLLOWER_50MHZ : RmiiClock::LEADER_25MHZ;
    bus.ext[0x0467] = follower ? 0x0FF3 : 0x0FE3;
  }
  config.dp83822Ioctrl1OwnedMask = ownedMask;
  config.dp83822Ioctrl1OwnedValue = ownedValue;
  bus.words[23] = p22Interface == MacInterface::RGMII ? 0x0241 :
      p22Interface == MacInterface::RMII ? (follower ? 0x00E1 : 0x0061) : 0x0041;
  CHECK(driver.bind(config).ok());
  OperationToken token;
  CHECK(driver.startInitialize({ResetKind::NONE}, budget(), token).inProgress());
  CHECK(drain(driver, bus, token).ok());
  take(driver, token);
}

// Return the wire offset of a completed target update and verify the
// independent five-frame RMW and four-frame readback in separate holds.
unsigned expectClockRoute(const Controller& bus, unsigned firstCall, uint16_t address, uint16_t expected) {
  for (unsigned call = firstCall; call + 1U < bus.calls; ++call) {
    const unsigned first = bus.callFirst[call];
    if (bus.callFirst[call + 1U] != first + 5U || bus.trace[first + 4U].target != address) { continue; }
    const uint16_t selectorWords[] = {0x001F, address, 0x401F};
    for (unsigned offset : {0U, 5U}) {
      for (unsigned i = 0; i < 3; ++i) {
        const auto& wire = bus.trace[first + offset + i];
        CHECK(wire.kind == FrameKind::WRITE && wire.reg == (i == 1 ? 14 : 13));
        CHECK(wire.value == selectorWords[i]);
      }
      CHECK(bus.trace[first + offset + 3U].kind == FrameKind::READ);
      CHECK(bus.trace[first + offset + 3U].reg == 14 && bus.trace[first + offset + 3U].target == address);
    }
    CHECK(bus.trace[first + 4U].kind == FrameKind::WRITE && bus.trace[first + 4U].reg == 14);
    CHECK(bus.trace[first + 4U].value == expected);
    return first + 4U;
  }
  CHECK(false);
  return bus.frames;
}

void p22ClockVectors() {
  using Source = Dp83822ClockSource;
  // GPIO1 and GPIO3 share 0462; GPIO2 uses 0463 low fields. Table
  // 8-81/82 selector values 3 and 5 have no clock assignment.
  struct Encoding { Source source; uint16_t low; uint16_t high; };
  constexpr Encoding rows[] = {
    {Source::MAC_IF, 0x0003, 0x0300}, {Source::XI, 0x0013, 0x1300},
    {Source::INTERNAL_25MHZ, 0x0023, 0x2300}, {Source::RMII_LEADER_50MHZ, 0x0043, 0x4300},
    {Source::FREE_RUNNING_125MHZ, 0x0063, 0x6300}, {Source::RECOVERED_125MHZ, 0x0073, 0x7300}
  };
  p22Interface = MacInterface::RMII;
  for (unsigned pin = 0; pin < 3; ++pin) for (const auto& row : rows) {
    Controller bus;
    Driver driver;
    initializeClockBoard(driver, bus);
    bus.words[16] = 1; // PHYSTS partner link.
    bus.ext[0x0462] = 0xA5DA;
    bus.ext[0x0463] = 0x35DA;
    auto profile = clockProfile(p22Interface);
    profile.gpioClock[pin] = row.source;
    profile.clockPinGrants = static_cast<uint8_t>(1U << pin);
    const uint16_t address = pin == 1U ? 0x0463 : 0x0462;
    const uint16_t expected = pin == 2U ? static_cast<uint16_t>(0x80DAU | row.high) :
        static_cast<uint16_t>((pin == 1U ? 0x3588U : 0xA588U) | row.low);
    const auto calls = bus.calls;
    InterfaceResult result;
    CHECK(driver.configureInterface(profile, result, {1000000, 1000}).ok());
    CHECK(result.verified && result.mutationCompleted && bus.ext[address] == expected);
    CHECK(bus.ext[pin == 1U ? 0x0462 : 0x0463] == (pin == 1U ? 0xA5DA : 0x35DA));
    expectClockRoute(bus, calls, address, expected);
    const auto clocks = bus.clocks, finished = bus.calls;
    const auto view = driver.interfaceSnapshot();
    const unsigned index = pin == 1U ? 11U : 10U;
    CHECK(view.desired.gpioClock[pin] == row.source && view.trust == ConfigurationTrust::VERIFIED);
    CHECK((view.validMask & (1U << index)) && view.raw[index] == expected);
    CHECK(!view.observedStale && bus.clocks == clocks && bus.calls == finished);
  }
}

void p22ClockAdmission() {
  using Source = Dp83822ClockSource;
  p22Interface = MacInterface::MII;
  for (bool clockFirst : {false,true}) {
    Controller b; Driver d; initializeClockBoard(d,b);
    auto col=clockProfile(MacInterface::MII);
    col.dp83822CompatibilityOwned=col.collisionFullDuplex=true;
    auto clock=clockProfile(MacInterface::MII);
    clock.gpioClock[1]=Source::XI; clock.clockPinGrants=2;
    const auto& first=clockFirst ? clock : col;
    const auto& second=clockFirst ? col : clock;
    InterfaceResult r;
    CHECK(d.configureInterface(first,r,{1000000,100}).ok());
    const auto calls=b.calls, times=b.clocks;
    CHECK(d.configureInterface(second,r,{1000000,100}).is(Err::INVALID_CONFIG));
    CHECK(b.calls==calls && b.clocks==times);
    // Releasing ownership leaves the old hardware routing intact. Preflight
    // must catch that conflict even without the prior desired profile.
    CHECK(d.configureInterface(clockProfile(MacInterface::MII),r,{1000000,100}).ok());
    const auto writes=b.mutations;
    CHECK(d.configureInterface(second,r,{1000000,100}).is(Err::INVALID_CONFIG));
    CHECK(!r.verified && !r.mutationPossible && b.mutations==writes);
    if (clockFirst) { b.ext[0x0463] &= 0xFFF8U; }
    else { b.words[17] &= 0xFFEFU; }
    CHECK(d.configureInterface(second,r,{1000000,100}).ok() && r.verified);
  }
  for (const auto mode : {MacInterface::MII, MacInterface::RMII, MacInterface::RGMII}) {
    p22Interface = mode;
    Controller bus;
    Driver driver;
    initializeClockBoard(driver, bus, 0x0077, 0x0023);
    const auto reject = [&](const InterfaceSettings& settings, Err reason) {
      const auto clocks = bus.clocks, frames = bus.frames;
      InterfaceResult sentinel;
      sentinel.transactions = 91;
      CHECK(driver.configureInterface(settings, sentinel, {1000000, 1000}).is(reason));
      CHECK(sentinel.transactions == 91 && bus.clocks == clocks && bus.frames == frames);
      CHECK(!driver.interfaceSnapshot().desiredValid);
    };
    auto profile = clockProfile(mode);
    profile.clockPinGrants = 7;
    for (auto code : {3, 5, 8, 254}) {
      profile.gpioClock[1] = static_cast<Source>(code);
      reject(profile, Err::INVALID_PARAM);
    }
    profile.gpioClock[1] = Source::UNOWNED;
    profile.gpioClock[0] = Source::FREE_RUNNING_125MHZ;
    reject(profile, Err::INVALID_CONFIG); // External owner requires internal 25 MHz.
    profile.gpioClock[0] = Source::INTERNAL_25MHZ;
    profile.clockPinGrants = 0;
    reject(profile, Err::INVALID_CONFIG);
    profile.clockPinGrants = 8;
    reject(profile, Err::INVALID_PARAM);
    profile.clockPinGrants = 7;
    if (mode != MacInterface::RMII) {
      profile.gpioClock[1] = Source::RMII_LEADER_50MHZ;
      reject(profile, Err::INVALID_CONFIG);
      profile.gpioClock[1] = Source::UNOWNED;
      profile.gpioClock[2] = Source::XI;
      reject(profile, Err::INVALID_CONFIG); // RX_D3 is MAC data.
    }
  }
  p22Interface = MacInterface::RMII;
  for (bool follower : {false, true}) {
    Controller bus;
    Driver driver;
    initializeClockBoard(driver, bus, 0, 0, follower);
    auto profile = clockProfile(p22Interface);
    profile.gpioClock[0] = Source::RECOVERED_125MHZ;
    profile.clockPinGrants = 1;
    if (follower) {
      profile.rmiiClock = RmiiClock::FOLLOWER_50MHZ;
      profile.referenceClockMHz = 50;
      profile.gpioClock[0] = Source::RMII_LEADER_50MHZ;
      const auto clocks = bus.clocks;
      InterfaceResult out;
      CHECK(driver.configureInterface(profile, out, {1000000, 1000}).is(Err::INVALID_CONFIG));
      CHECK(bus.clocks == clocks);
      profile.gpioClock[0] = Source::RECOVERED_125MHZ;
    }
    bus.words[16] = 0;
    const auto first = bus.frames, writes = bus.mutations;
    InterfaceResult result;
    CHECK(driver.configureInterface(profile, result, {1000000, 1000}).is(Err::INVALID_CONFIG));
    CHECK(bus.mutations == writes && !result.verified && !result.mutationPossible);
    bool sampled = false;
    for (unsigned i = first; i < bus.frames; ++i) {
      if (bus.trace[i].kind == FrameKind::READ && bus.trace[i].target == 16) { sampled = true; }
    }
    CHECK(sampled);
  }
}

void p22ClockReplayAndFaults() {
  using Source = Dp83822ClockSource;
  p22Interface = MacInterface::RMII;
  auto profile = clockProfile(p22Interface);
  profile.clockPinGrants = 7;
  profile.gpioClock[0] = Source::FREE_RUNNING_125MHZ;
  profile.gpioClock[1] = Source::XI;
  profile.gpioClock[2] = Source::RMII_LEADER_50MHZ;
  unsigned cost = 0, gpioStart = 0, gpioHold = 0;
  {
    Controller bus;
    Driver driver;
    initializeClockBoard(driver, bus);
    const auto first = bus.frames, calls = bus.calls;
    InterfaceResult result;
    CHECK(driver.configureInterface(profile, result, {1000000, 1000}).ok());
    gpioStart = expectClockRoute(bus, calls, 0x0462, 0x4363) - first - 4U;
    expectClockRoute(bus, calls, 0x0463, 0x0013);
    while (calls + gpioHold < bus.calls && bus.callFirst[calls + gpioHold] != first + gpioStart) { ++gpioHold; }
    CHECK(calls + gpioHold < bus.calls);
    if (calls + gpioHold >= bus.calls) { return; }
    cost = result.attemptedFrames;
    const auto beforeReset = bus.calls;
    OperationToken token;
    CHECK(driver.startInitialize({ResetKind::HARD}, budget(), token).inProgress());
    CHECK(drain(driver, bus, token).ok());
    CHECK(take(driver, token).persistentRestored && driver.isInitialized());
    expectClockRoute(bus, beforeReset, 0x0462, 0x4363);
    expectClockRoute(bus, beforeReset, 0x0463, 0x0013);
    CHECK(bus.hard == 1 && bus.ext[0x0462] == 0x4363 && bus.ext[0x0463] == 0x0013);
  }
  for (unsigned cut = gpioStart; cut < cost; ++cut) for (bool accepted : {false, true}) {
    Controller bus;
    Driver driver;
    initializeClockBoard(driver, bus);
    const auto first = bus.frames;
    bus.failFrame = static_cast<int>(first + cut);
    bus.acceptedFailure = accepted;
    InterfaceResult result;
    CHECK(driver.configureInterface(profile, result, {1000000, cost}).is(Err::MDIO_TIMEOUT));
    CHECK(!result.verified && result.completedFrames == cut && result.attemptedFrames == cut + 1);
    CHECK(driver.operationSnapshot().cleanupOwed == result.mutationPossible);
    CHECK(bus.ext[0x0462] == ((cut > gpioStart + 4U || (cut == gpioStart + 4U && accepted)) ? 0x4363 : 0));
    CHECK(bus.ext[0x0463] == ((cut > gpioStart + 13U || (cut == gpioStart + 13U && accepted)) ? 0x0013 : 0));
  }
  for (unsigned hold = 0; hold < 4; ++hold) {
    Controller bus;
    Driver driver;
    initializeClockBoard(driver, bus);
    bus.releaseCall = static_cast<int>(bus.calls + gpioHold + hold);
    InterfaceResult result;
    CHECK(driver.configureInterface(profile, result, {1000000, cost}).is(Err::MDIO_ERROR));
    CHECK(result.release.is(Err::MDIO_ERROR) && result.primary.ok() && !result.verified);
    CHECK(result.mutationPossible && driver.operationSnapshot().cleanupOwed);
  }
  for (auto wrongBit : {0x0001, 0x0040, 0x0100, 0x4000}) {
    Controller bus;
    Driver driver;
    initializeClockBoard(driver, bus);
    bus.corruptFrame = static_cast<int>(bus.frames + gpioStart + 8U);
    bus.corruptMask = static_cast<uint16_t>(wrongBit);
    InterfaceResult result;
    CHECK(driver.configureInterface(profile, result, {1000000, cost}).is(Err::CONFIG_MISMATCH));
    CHECK(result.mismatch.valid && result.mismatch.registerAddress == 0x0462 && result.mismatch.mask == 0x7777);
    CHECK(result.mismatch.expected == 0x4363 && result.mismatch.observed == (0x4363 ^ wrongBit));
    CHECK(driver.operationSnapshot().cleanupOwed && bus.ext[0x0463] == 0);
  }
  Controller bus;
  Driver driver;
  initializeClockBoard(driver, bus);
  const auto frames = bus.frames;
  InterfaceResult result;
  CHECK(driver.configureInterface(profile, result, {1000000, cost - 1U}).is(Err::OPERATION_TIMEOUT));
  CHECK(driver.configureInterface(profile, result, {bus.now + 1U, cost}).is(Err::OPERATION_TIMEOUT));
  CHECK(bus.frames == frames && !driver.interfaceSnapshot().desiredValid);
}

void p22ClockOutputs() {
  const auto priorVariant = test::declaredVariant;
  const auto priorInterface = p22Interface;
  for (const auto variant : {Variant::DP83822I, Variant::DP83822H, Variant::DP83822IF, Variant::DP83822HF}) {
    test::declaredVariant = variant;
    p22ClockVectors();
    p22ClockAdmission();
    p22ClockReplayAndFaults();
  }
  test::declaredVariant = priorVariant;
  p22Interface = priorInterface;
}

// SNLS505H tables 8-34/132/133/137..142. The transport stores each
// DEVAD independently; only MMD3/0016 clears on read for this part.
void p22EeeFailures() {
  test::declaredVariant=Variant::DP83822I;
  // Each owned policy word costs a five-frame update and four-frame readback.
  // Locate the first advertisement batch independently of the earlier board,
  // capability and optional pin checks. Jump only at callback admission.
  for (bool route : {false,true}) {
    auto policy=settings();
    if (route) { policy.txErPinOwned=true; policy.txErPin=Dp83822TxErPin::COL; }
    Controller reference; Driver baseline; ready(baseline,reference);
    const auto start=reference.frames;
    configured(baseline,reference,policy);
    const auto prefix=findWrite(reference,start,7,0x003C,2)-4U-start;
    const unsigned frames=route?36U:18U, calls=route?8U:4U;
    for (unsigned scenario=0;scenario<3;++scenario) {
      Controller b; Driver d; ready(d,b);
      OperationToken t;
      const auto first=b.frames, mutations=b.mutations;
      CHECK(d.startConfigureEee(policy,budget(prefix+frames-(scenario==0?1U:0U)),t).inProgress());
      while (b.frames<first+prefix && poll(d,b,t).inProgress()) {}
      CHECK(b.frames==first+prefix && b.mutations==mutations);
      const auto before=b.calls;
      b.jumpClockCall=b.clocks+2;
      b.jumpClockTo=1000000U-1U-4U*frames-8U*calls-(scenario==2?1U:0U);
      const auto status=poll(d,b,t);
      if (scenario==2) {
        CHECK(status.inProgress() && b.calls==before+1 && b.frames==first+prefix+5 && b.mutations==mutations+1);
        CHECK(d.cancel(t).ok() && take(d,t).cleanupOwed);
      } else {
        CHECK(status.is(Err::OPERATION_TIMEOUT) && b.calls==before && b.mutations==mutations);
        CHECK(status.detail==static_cast<int32_t>(scenario==0?TimeoutDetail::FRAME_BUDGET:TimeoutDetail::BOUND_ADMISSION));
        CHECK(!take(d,t).mutationAttempted);
      }
    }
  }
  auto want=settings();
  want.txErPin=Dp83822TxErPin::COL;
  want.txErPinOwned=true;
  unsigned firstWrite=0,end=0;
  {
    Controller bus; Driver driver; ready(driver,bus);
    const auto first=bus.frames;
    configured(driver,bus,want);
    firstWrite=findWrite(bus,first,7,0x003C,2)-first;
    end=findWrite(bus,first,31,0x04D0,0x4FCF)-first;
  }
  // Cover both selectors, address, data and readback frames. Unconfirmed
  // writes can change the register even when the caller receives an error.
  for (unsigned i=0;i<=end+16U;++i) {
    Controller bus; Driver driver; ready(driver,bus);
    const auto first=bus.frames;
    bus.failFrame=static_cast<int>(first+i);
    const auto token=configure(driver,bus,want);
    CHECK(drain(driver,bus,token).is(Err::MDIO_TIMEOUT));
    const auto result=take(driver,token);
    CHECK(result.status.is(Err::MDIO_TIMEOUT) && !result.persistentRestored);
    CHECK(driver.eeeSnapshot().trust==ConfigurationTrust::DIRTY);
    CHECK(bus.frames==first+i+1U && bus.calls==bus.releases);
    if (i>=firstWrite) CHECK(result.mutationPossible && result.cleanupOwed);
  }
  {
    Controller bus; Driver driver; ready(driver,bus);
    const auto first=bus.frames;
    const auto token=configure(driver,bus,want);
    while (bus.frames<=first+firstWrite) CHECK(poll(driver,bus,token).inProgress());
    const auto before=bus.frames;
    CHECK(driver.cancel(token).ok());
    const auto result=take(driver,token);
    CHECK(result.status.is(Err::CANCELLED) && result.cleanupOwed && result.mutationCompleted);
    CHECK(bus.frames==before);
  }
  {
    Controller bus; Driver driver; ready(driver,bus);
    bus.ext[0x0463]=3; // GPIO2 currently drives a clock.
    const auto count=bus.mutations;
    auto token=configure(driver,bus,want);
    CHECK(drain(driver,bus,token).is(Err::CONFIG_MISMATCH));
    const auto result=take(driver,token);
    CHECK(result.mismatch.registerAddress==0x0463 && bus.mutations==count);
    bus.ext[0x0463]=0; bus.ext[0x003E]=0x0050; // TX SFD owns COL.
    token=configure(driver,bus,want);
    CHECK(drain(driver,bus,token).is(Err::CONFIG_MISMATCH));
    CHECK(take(driver,token).mismatch.registerAddress==0x003E && bus.mutations==count);
    bus.ext[0x003E]=0; bus.words[0x11]=0x10; // COL remains a driven full-duplex output.
    token=configure(driver,bus,want);
    CHECK(drain(driver,bus,token).is(Err::CONFIG_MISMATCH));
    CHECK(take(driver,token).mismatch.registerAddress==0x11 && bus.mutations==count);
  }
  for (bool power : {false,true}) {
    Controller bus; Driver driver; ready(driver,bus);
    bus.poisonBmcrFrame=static_cast<int>(bus.frames);
    PowerSnapshot p; EeeSnapshot e;
    CHECK(!(power ? driver.readPowerStatus(p,budget().io) : driver.readEeeStatus(e,budget().io)).ok());
    CHECK(!driver.isInitialized() && driver.strapSnapshot().sor1Valid && !driver.strapSnapshot().stale);
  }
  for (unsigned i=0;i<39;++i) {
    Controller bus; Driver driver; ready(driver,bus);
    EeeSnapshot output; output.control=0xCAFE;
    bus.mmd3[0x16]=29;
    bus.failFrame=static_cast<int>(bus.frames+i);
    CHECK(driver.readEeeStatus(output,{1000000,39}).is(Err::MDIO_TIMEOUT));
    CHECK(output.control==0xCAFE && driver.eeeSnapshot().stale);
    if (i>23) CHECK(driver.eeeSnapshot().wakeErrorsValid && driver.eeeSnapshot().wakeErrors==29);
    if (i<23) CHECK(bus.mmd3[0x16]==29);
  }
}
void p22EeeMedia(Variant part) {
  for (const auto interface : {MacInterface::RMII,MacInterface::RGMII}) {
    Controller bus; Driver driver; auto board=bus.config();
    board.interface=interface;
    if (interface==MacInterface::RMII) {
      board.rmiiClock=RmiiClock::FOLLOWER_50MHZ;
      bus.ext[0x0467]=0x0FF3; bus.words[0x17]=0x00E1;
    } else {
      bus.ext[0x0467]=0x0DC3; bus.words[0x17]=0x0241;
    }
    OperationToken token{};
    CHECK(driver.bind(board).ok());
    CHECK(driver.startInitialize({ResetKind::NONE},budget(),token).inProgress());
    CHECK(drain(driver,bus,token).ok()); take(driver,token);
    LinkSettings profile; profile.advertisement.technologyMask=8;
    CHECK(driver.startConfigure(profile,{},budget(),token).inProgress());
    CHECK(drain(driver,bus,token).ok()); take(driver,token);
    for (unsigned flags=0;flags<8;++flags) {
      auto want=settings();
      want.bypassBit3=(flags&4U)==0U;
      want.disableNextPageReception=(flags&2U)!=0U;
      want.shutdownRxDuringQuiet=(flags&1U)!=0U;
      configured(driver,bus,want);
      CHECK(bus.ext[0x04D1]==static_cast<uint16_t>(0x9E01|(flags<<1U)));
    }
  }
  if (part==Variant::DP83822IF || part==Variant::DP83822HF) {
    {
      Controller bus; Driver driver; bus.fiberBoot=true; bus.defaults();
      auto board=bus.config(); board.dp83822BootMedium=Dp83822BootMedium::FIBER;
      InitializeOptions init; init.reset=ResetKind::NONE; init.rxClock=PcsRxClock::STOPPABLE;
      OperationToken token{};
      CHECK(driver.bind(board).ok() && driver.startInitialize(init,budget(),token).inProgress());
      CHECK(drain(driver,bus,token).ok()); take(driver,token);
      CHECK(!(bus.words[10]&0x4000U) && bus.mmd3[0]==0x400);
      LinkSettings link; link.advertisement.technologyMask=8;
      CHECK(driver.startConfigure(link,budget(),token).inProgress() && drain(driver,bus,token).ok()); take(driver,token);
      configured(driver,bus,settings());
      init.reset=ResetKind::HARD;
      CHECK(driver.startInitialize(init,budget(),token).inProgress() && drain(driver,bus,token).ok()); take(driver,token);
      CHECK(!(bus.words[10]&0x4000U) && bus.mmd3[0]==0x400 && bus.mmd7[0x3C]==2);
    }
    Controller bus; Driver driver; auto board=bus.config();
    board.medium=Medium::FIBER;
    bus.ext[0x0467]=0x08C3; bus.words[10]=0x4082;
    OperationToken token{};
    CHECK(driver.bind(board).ok());
    CHECK(driver.startInitialize({ResetKind::NONE},budget(),token).inProgress());
    CHECK(drain(driver,bus,token).ok()); take(driver,token);
    const auto calls=bus.calls, clocks=bus.clocks;
    EeeSnapshot sample;
    CHECK(driver.startConfigureEee(settings(),budget(),token).is(Err::UNSUPPORTED));
    CHECK(driver.readEeeStatus(sample,{1000000,39}).is(Err::UNSUPPORTED));
    CHECK(bus.calls==calls && bus.clocks==clocks);
  }
}
void p22Eee() {
  for (const auto part : {Variant::DP83822I, Variant::DP83822H, Variant::DP83822IF, Variant::DP83822HF}) {
    test::declaredVariant=part;
    p22EeeMedia(part);
    Controller bus;
    Driver driver;
    ready(driver,bus);
    bus.mmd7[0x3D]=2;
    EeeSnapshot strap{};
    CHECK(driver.readEeeStatus(strap,{1000000,39}).ok());
    CHECK(!strap.desiredValid && strap.negotiatedValid && strap.negotiated);
    bus.ext[0x04D1]&=0xFFF7;
    CHECK(driver.readEeeStatus(strap,{1000000,39}).ok());
    CHECK(strap.negotiatedValid && !strap.negotiated);
    bus.words[1]=0; bus.words[0x10]=0;
    CHECK(driver.readEeeStatus(strap,{1000000,39}).ok() && !strap.negotiatedValid);
    bus.words[1]=0x0024; bus.words[0x10]=0x0015;
    auto want=settings();
    want.txErPin=Dp83822TxErPin::INT_PWRDN;
    OperationToken token{};
    const auto calls=bus.calls, clocks=bus.clocks;
    CHECK(driver.startConfigureEee(want,budget(),token).is(Err::INVALID_CONFIG));
    CHECK(bus.calls==calls && bus.clocks==clocks);
    want.txErPinOwned=true;
    bus.mmd7[0x3C]=0x0080;
    const auto first=bus.frames;
    configured(driver,bus,want);
    CHECK(bus.hard==0);
    CHECK(bus.ext[0x003F]==0xB6F0 && bus.ext[0x04D0]==0x4FAF);
    CHECK(bus.ext[0x04D1]==0x9E0B && bus.mmd7[0x3C]==0x0082);
    CHECK(writes(bus,first,31,0x04D3)==0);
    const auto adv=findWrite(bus,first,7,0x003C,0x0082);
    literalMmd(bus,adv-4,7,0x003C,FrameKind::READ);
    auto view=driver.eeeSnapshot();
    CHECK(view.txErPtpValid && view.txErPtp==0xB6F0 && view.txErControlValid && view.txErControl==0x4FAF);
    bus.mmd7[0x3D]=2;
    bus.mmd3[1]=0x0F40;
    bus.mmd3[0x16]=0xFFFF;
    const auto before=bus.frames;
    CHECK(driver.readEeeStatus(view,{1000000,38}).is(Err::OPERATION_TIMEOUT));
    CHECK(bus.frames==before);
    CHECK(driver.readEeeStatus(view,{1000000,39}).ok());
    CHECK(view.status==0x0F40 && bus.mmd3[1]==0x0F40);
    CHECK(view.wakeErrorsValid && view.wakeErrors==0xFFFF && bus.mmd3[0x16]==0);
    CHECK(view.negotiatedValid && view.negotiated && bus.frames==before+39);
    literalMmd(bus,before+16,7,0x003D,FrameKind::READ);
    CHECK(driver.eeeSnapshot().status==view.status && bus.frames==before+39);
    LpiResult lpi{};
    CHECK(driver.startLpi({},lpi,{1000000,100}).is(Err::UNSUPPORTED));
    CHECK(bus.frames==before+39);
    want.txErPin=Dp83822TxErPin::COL;
    want.bypassBit3=true;
    want.disableNextPageReception=true;
    want.shutdownRxDuringQuiet=false;
    configured(driver,bus,want);
    CHECK(bus.ext[0x003F]==0xB7F0 && bus.ext[0x04D0]==0x4FCF);
    CHECK(bus.ext[0x04D1]==0x9E05);
    CHECK(driver.readEeeStatus(view,{1000000,39}).ok() && !view.negotiatedValid);
    want.enabled=false; want.txErPin=Dp83822TxErPin::NONE;
    configured(driver,bus,want);
    CHECK(bus.ext[0x04D1]==0x9E04 && bus.mmd7[0x3C]==0x0080);
    want.txErPin=Dp83822TxErPin::NONE_ALTERNATE;
    configured(driver,bus,want);
    CHECK(bus.ext[0x003F]==0xB4F0 && bus.ext[0x04D0]==0x0FEF);
    want.txErPin=Dp83822TxErPin::NONE;
    configured(driver,bus,want);
    CHECK(bus.ext[0x003F]==0xB4F0 && bus.ext[0x04D0]==0x0F8F);
    CHECK(driver.startInitialize({ResetKind::HARD},budget(),token).inProgress());
    CHECK(drain(driver,bus,token).ok()); take(driver,token);
    CHECK(bus.hard==1 && bus.ext[0x04D1]==0x9E04);
    bus.mmd3[0]=0x0140;
    InitializeOptions clockPolicy;
    clockPolicy.reset=ResetKind::NONE; clockPolicy.rxClock=PcsRxClock::STOPPABLE;
    CHECK(driver.startInitialize(clockPolicy,budget(),token).inProgress());
    CHECK(drain(driver,bus,token).ok()); take(driver,token);
    CHECK(bus.mmd3[0]==0x0540 && driver.eeeSnapshot().pcsControl==0x0540);
    // The full-pass budget and late release keep a consumed wake-error count.
    bus.mmd3[0x16]=17; bus.releaseCall=static_cast<int>(bus.calls)+5;
    EeeSnapshot unchanged{};
    CHECK(driver.readEeeStatus(unchanged,{1000000,39}).is(Err::MDIO_ERROR));
    CHECK(!unchanged.valid && driver.eeeSnapshot().wakeErrors==17 && driver.eeeSnapshot().wakeErrorsValid);
    CHECK(bus.mmd3[0x16]==0 && bus.releases==bus.calls);
  }
  p22EeeFailures();
  test::declaredVariant=Variant::DP83826I;
}

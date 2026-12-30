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
// SNLS505H tables 7-13, 8-23, 8-84 and 8-137. Start with RX running.
void p22RmiiClock(Driver& d, Controller& b, bool leader, bool declared, bool approved) {
  b.p22RmiiSor=leader ? 0x0FE3 : 0x0FF3;
  b.defaults();
  auto board=b.config();
  board.interface=MacInterface::RMII;
  board.clockLossApproved=approved;
  if (declared) { board.rmiiClock=leader ? RmiiClock::LEADER_25MHZ : RmiiClock::FOLLOWER_50MHZ; }
  CHECK(d.bind(board).ok());
}

// Stop before SOR1, before HARD or just before the second CR2
// read. The fake starts with 0140h to make the bit 10 update observable.
void p22CutClock(Driver& d, Controller& b, unsigned cut) {
  const auto first=b.frames, hard=b.hard;
  const InitializeOptions stop{ResetKind::HARD,FunctionalMode::RETAIN,PcsRxClock::STOPPABLE};
  OperationToken t;
  if (cut==6) { b.failFrame=static_cast<int>(first+5); } // SOR1 data read.
  CHECK(d.startInitialize(stop,cut==6 ? budget() : budget(cut),t).inProgress());
  CHECK(d.eeeSnapshot().rxClock==PcsRxClock::STOPPABLE && b.frames==first);
  const auto status=drain(d,b,t);
  const auto result=take(d,t);
  if (cut==6) {
    CHECK(status.is(Err::MDIO_TIMEOUT) && status.detail==-29029 && b.trace[first+5].target==0x0467);
  } else {
    CHECK(status.is(Err::OPERATION_TIMEOUT) && status.detail==static_cast<int32_t>(TimeoutDetail::FRAME_BUDGET));
  }
  CHECK(b.frames==first+cut && b.hard==hard+(cut==29 ? 1U : 0U));
  CHECK(result.commandAccepted==(cut==29) && result.cleanupOwed==(cut==29) && !result.persistentRestored);
  CHECK(d.operationSnapshot().cleanupOwed==(cut==29));
  CHECK(writes(b,first,3,0)==0 && b.mmd3[0]==0x0140);
  CHECK(d.eeeSnapshot().rxClock==PcsRxClock::STOPPABLE);
}

void p22ClockRecovery() {
  for (bool leader : {false,true}) for (bool continuous : {false,true}) {
    for (unsigned cut : {17U,29U,6U}) {
      std::array<Wire,29+26> reference{};
      for (bool declared : {true,false}) {
        Controller b; Driver d; p22RmiiClock(d,b,leader,declared,leader);
        OperationToken t;
        if (continuous) {
          CHECK(d.startInitialize({ResetKind::NONE,FunctionalMode::RETAIN,PcsRxClock::CONTINUOUS},budget(),t).inProgress());
          CHECK(drain(d,b,t).ok() && take(d,t).persistentRestored);
        }
        const auto first=b.frames;
        p22CutClock(d,b,cut);
        const auto resume=b.frames;
        CHECK(d.startInitialize({ResetKind::NONE},budget(26),t).inProgress());
        CHECK(drain(d,b,t).ok());
        const auto result=take(d,t);
        CHECK(result.persistentRestored && !result.cleanupOwed && !result.commandAccepted);
        CHECK(b.frames==resume+26 && writes(b,resume,3,0)==1 && b.mmd3[0]==0x0540);
        literalMmd(b,resume+17,3,0,FrameKind::READ);
        const auto& write=b.trace[resume+21];
        CHECK(write.kind==FrameKind::WRITE && write.reg==14 && write.devad==3 && write.target==0 && write.value==0x0540);
        literalMmd(b,resume+22,3,0,FrameKind::READ);
        const auto observed=d.eeeSnapshot();
        CHECK(observed.rxClock==PcsRxClock::STOPPABLE && observed.pcsControlValid && observed.pcsControl==0x0540);
        for (unsigned i=0; i<cut+26; ++i) {
          const auto& f=b.trace[first+i];
          if (declared) { reference[i]=f; }
          else {
            const auto& expected=reference[i];
            CHECK(f.kind==expected.kind && f.reg==expected.reg && f.value==expected.value &&
                  f.target==expected.target && f.devad==expected.devad);
          }
        }
      }
    }
  }
}

void p22ClockRollback() {
  for (auto prior : {PcsRxClock::RETAIN,PcsRxClock::CONTINUOUS}) for (unsigned cut : {2U,29U}) {
    Controller b; Driver d; p22RmiiClock(d,b,false,false,false);
    OperationToken t;
    if (prior==PcsRxClock::CONTINUOUS) {
      CHECK(d.startInitialize({ResetKind::NONE,FunctionalMode::RETAIN,prior},budget(),t).inProgress());
      CHECK(drain(d,b,t).ok() && take(d,t).persistentRestored);
    }
    b.p22RmiiSor=0x0FE3;
    if (cut==2) { b.defaults(); } // Otherwise only HARD relatches the leader.
    p22CutClock(d,b,cut);
    if (cut==2 && prior==PcsRxClock::CONTINUOUS) {
      p22CutClock(d,b,cut); // A repeated request must keep the original rollback policy.
    }
    const auto first=b.frames, mutations=b.mutations;
    CHECK(d.startInitialize({ResetKind::HARD},budget(),t).inProgress());
    const auto status=drain(d,b,t);
    CHECK(status.is(Err::INVALID_CONFIG) && status.detail==static_cast<int32_t>(ConfigDetail::SOURCE_GATE));
    const auto refused=take(d,t);
    CHECK(!refused.commandAccepted && !refused.mutationAttempted && refused.cleanupOwed==(cut==29));
    CHECK(b.frames==first+11 && b.mutations==mutations && writes(b,first,3,0)==0);
    CHECK(d.eeeSnapshot().rxClock==prior && b.mmd3[0]==0x0140);
    CHECK(d.startInitialize({ResetKind::NONE},budget(),t).inProgress());
    CHECK(drain(d,b,t).ok() && take(d,t).persistentRestored);
    CHECK(d.eeeSnapshot().rxClock==prior && b.mmd3[0]==0x0140);
  }
  for (bool rebind : {false,true}) {
    Controller b; Driver d; p22RmiiClock(d,b,true,false,false);
    p22CutClock(d,b,2);
    if (rebind) { p22RmiiClock(d,b,true,false,false); }
    const auto policy=rebind ? PcsRxClock::RETAIN : PcsRxClock::CONTINUOUS;
    OperationToken t;
    CHECK(d.startInitialize({ResetKind::NONE,FunctionalMode::RETAIN,policy},budget(),t).inProgress());
    CHECK(drain(d,b,t).ok() && take(d,t).persistentRestored);
    CHECK(d.eeeSnapshot().rxClock==policy && b.mmd3[0]==0x0140 && writes(b,0,3,0)==(rebind ? 0U : 1U));
  }
}

void p22ClockRetryLeader() {
  for (auto prior : {PcsRxClock::RETAIN,PcsRxClock::CONTINUOUS}) for (unsigned cut : {6U,17U,29U}) {
    Controller b; Driver d; p22RmiiClock(d,b,false,false,false);
    OperationToken t;
    if (prior==PcsRxClock::CONTINUOUS) {
      CHECK(d.startInitialize({ResetKind::NONE,FunctionalMode::RETAIN,prior},budget(),t).inProgress());
      CHECK(drain(d,b,t).ok() && take(d,t).persistentRestored);
    }
    p22CutClock(d,b,cut);
    const auto first=b.frames, hard=b.hard;
    b.p22RmiiSor=0x0FE3; // Only the retry HARD reveals the unapproved leader.
    CHECK(b.ext[0x0467]==0x0FF3);
    CHECK(d.startInitialize({ResetKind::HARD,FunctionalMode::RETAIN,PcsRxClock::RETAIN},budget(),t).inProgress());
    CHECK(drain(d,b,t).is(Err::INVALID_CONFIG));
    const auto refused=take(d,t);
    CHECK(refused.commandAccepted && b.hard==hard+1 && b.ext[0x0467]==0x0FE3);
    CHECK(refused.status.is(Err::INVALID_CONFIG) && refused.status.detail==static_cast<int32_t>(ConfigDetail::SOURCE_GATE));
    CHECK(refused.cleanupOwed && !refused.persistentRestored && d.operationSnapshot().cleanupOwed);
    CHECK(d.eeeSnapshot().rxClock==prior);
    CHECK(writes(b,first,3,0)==0 && b.mmd3[0]==0x0140);
  }
}

void p22ComplianceUncheckedClock() {
  for (auto prior : {PcsRxClock::RETAIN,PcsRxClock::CONTINUOUS}) for (bool approved : {false,true}) {
    Controller b; Driver d; p22RmiiClock(d,b,false,false,approved);
    OperationToken t;
    CHECK(d.startInitialize({ResetKind::NONE,FunctionalMode::RETAIN,prior},budget(),t).inProgress());
    CHECK(drain(d,b,t).ok() && take(d,t).persistentRestored);
    ComplianceOptions tx;
    tx.mode=ComplianceMode::TX100;
    tx.maintenanceAdmitted=tx.macStopped=tx.fixtureAdmitted=tx.hardResetAdmitted=true;
    CHECK(d.startCompliance(tx,budget(),t).inProgress());
    CHECK(drain(d,b,t).ok() && take(d,t).temporaryMayBeActive);
    CHECK(b.ext[0x0467]==0x0FF3 && b.hard==1);
    b.p22RmiiSor=0x0FE3;
    p22CutClock(d,b,29);
    CHECK(b.ext[0x0467]==0x0FE3 && d.operationSnapshot().temporaryMayBeActive);

    const auto first=b.frames, hard=b.hard;
    CHECK(d.stopCompliance(budget(21),t).inProgress());
    CHECK(drain(d,b,t).ok());
    const auto stopped=take(d,t);
    CHECK(stopped.commandAccepted && stopped.protocolComplete && !stopped.persistentRestored);
    CHECK(!stopped.temporaryMayBeActive && stopped.cleanupOwed);
    CHECK(!d.operationSnapshot().temporaryMayBeActive && d.operationSnapshot().cleanupOwed);
    CHECK(b.frames==first+21 && b.hard==hard+1);
    const auto& reset=b.trace[first+17];
    CHECK(reset.kind==FrameKind::WRITE && reset.reg==0x1F && reset.value==0x8000);
    CHECK(writes(b,first,3,0)==0 && d.eeeSnapshot().rxClock==PcsRxClock::STOPPABLE);

    const auto resume=b.frames;
    CHECK(d.startInitialize({ResetKind::HARD},budget(),t).inProgress());
    const auto status=drain(d,b,t);
    const auto result=take(d,t);
    if (approved) {
      CHECK(status.ok() && result.persistentRestored && !result.cleanupOwed);
      CHECK(writes(b,resume,3,0)==1 && b.mmd3[0]==0x0540);
      const auto write=findWrite(b,resume,3,0,0x0540);
      literalMmd(b,write+1,3,0,FrameKind::READ);
      const auto observed=d.eeeSnapshot();
      CHECK(observed.rxClock==PcsRxClock::STOPPABLE && observed.pcsControlValid && observed.pcsControl==0x0540);
    } else {
      CHECK(status.is(Err::INVALID_CONFIG) && status.detail==static_cast<int32_t>(ConfigDetail::SOURCE_GATE));
      CHECK(!result.mutationAttempted && result.cleanupOwed && writes(b,resume,3,0)==0);
      CHECK(d.eeeSnapshot().rxClock==prior);
      CHECK(d.startInitialize({ResetKind::HARD},budget(),t).inProgress());
      CHECK(drain(d,b,t).ok() && take(d,t).persistentRestored);
      CHECK(d.eeeSnapshot().rxClock==prior && b.mmd3[0]==0x0140);
    }
  }
}

void p22VerifyUncheckedClock() {
  for (auto prior : {PcsRxClock::RETAIN,PcsRxClock::CONTINUOUS}) for (bool explicitStop : {false,true}) {
    Controller b; Driver d; p22RmiiClock(d,b,false,false,false);
    OperationToken t;
    CHECK(d.startInitialize({ResetKind::NONE,FunctionalMode::RETAIN,prior},budget(),t).inProgress());
    CHECK(drain(d,b,t).ok() && take(d,t).persistentRestored);
    const auto mutations=b.mutations;
    p22CutClock(d,b,17);
    b.ext[0x0467]=0x0FE3;
    b.words[0x17]=0x0061;
    // VERIFY compares the requested bit without deciding the grant.
    CHECK(d.startVerify(budget(),t).inProgress());
    CHECK(drain(d,b,t).is(Err::CONFIG_MISMATCH));
    const auto mismatch=take(d,t).mismatch;
    CHECK(mismatch.valid && mismatch.mmd && mismatch.devad==3 && mismatch.registerAddress==0 &&
          mismatch.mask==0x8400 && mismatch.expected==0x0400 && mismatch.observed==0x0140);
    CHECK(d.eeeSnapshot().rxClock==PcsRxClock::STOPPABLE && b.mutations==mutations);
    if (explicitStop) {
      const auto calls=b.calls, clocks=b.clocks;
      const auto before=d.operationSnapshot();
      OperationToken sentinel{999};
      for (unsigned attempt=0; attempt<2; ++attempt) {
        const auto start=d.startInitialize({ResetKind::NONE,FunctionalMode::RETAIN,PcsRxClock::STOPPABLE},budget(),sentinel);
        CHECK(start.is(Err::INVALID_CONFIG) && start.detail==static_cast<int32_t>(ConfigDetail::SOURCE_GATE));
        CHECK(sentinel.value==999 && b.calls==calls && b.clocks==clocks);
        const auto slot=d.operationSnapshot();
        CHECK(slot.state==OperationState::IDLE && slot.token.value==before.token.value && slot.cleanupOwed==before.cleanupOwed);
        CHECK(d.eeeSnapshot().rxClock==PcsRxClock::STOPPABLE);
      }
    }
    CHECK(d.startInitialize({ResetKind::NONE},budget(),t).inProgress());
    const auto status=drain(d,b,t);
    CHECK(status.is(Err::INVALID_CONFIG) && status.detail==static_cast<int32_t>(ConfigDetail::SOURCE_GATE));
    CHECK(!take(d,t).mutationAttempted && b.mutations==mutations);
    CHECK(d.eeeSnapshot().rxClock==prior);
    CHECK(d.startInitialize({ResetKind::NONE},budget(),t).inProgress());
    CHECK(drain(d,b,t).ok() && take(d,t).persistentRestored);
    CHECK(d.eeeSnapshot().rxClock==prior && b.mmd3[0]==0x0140);
  }
}

void p22ClockGrants() {
  for (auto reset : {ResetKind::NONE,ResetKind::HARD}) {
    const InitializeOptions stop{reset,FunctionalMode::RETAIN,PcsRxClock::STOPPABLE};
    for (bool declared : {true,false}) {
      Controller b; Driver d; p22RmiiClock(d,b,true,declared,false);
      OperationToken t{999};
      const auto start=d.startInitialize(stop,budget(),t);
      CHECK(!b.calls && !b.clocks);
      if (declared) {
        CHECK(start.is(Err::INVALID_CONFIG) && start.detail==static_cast<int32_t>(ConfigDetail::SOURCE_GATE));
        CHECK(t.value==999);
      } else {
        CHECK(start.inProgress());
        const auto status=drain(d,b,t);
        CHECK(status.is(Err::INVALID_CONFIG) && status.detail==static_cast<int32_t>(ConfigDetail::SOURCE_GATE));
        const auto result=take(d,t);
        CHECK(!result.commandAccepted && !result.mutationAttempted && !result.cleanupOwed);
        CHECK(b.frames==11 && b.trace[10].kind==FrameKind::READ && b.trace[10].reg==10);
      }
      CHECK(!b.hard && !b.mutations && b.mmd3[0]==0x0140 && d.eeeSnapshot().rxClock==PcsRxClock::RETAIN);
      for (auto prior : {PcsRxClock::RETAIN,PcsRxClock::CONTINUOUS}) {
        const InitializeOptions policy{ResetKind::NONE,FunctionalMode::RETAIN,prior};
        CHECK(d.startInitialize(policy,budget(),t).inProgress());
        CHECK(drain(d,b,t).ok()); take(d,t);
        CHECK(d.isInitialized() && d.eeeSnapshot().rxClock==prior && b.mmd3[0]==0x0140);
        const auto calls=b.calls, clocks=b.clocks, frames=b.frames;
        const auto refused=d.startInitialize(stop,budget(),t);
        CHECK(refused.is(Err::INVALID_CONFIG) && refused.detail==static_cast<int32_t>(ConfigDetail::SOURCE_GATE));
        CHECK(d.isInitialized() && d.eeeSnapshot().rxClock==prior && b.calls==calls && b.clocks==clocks);
        if (refused.inProgress()) { CHECK(d.cancel(t).ok()); take(d,t); }
        CHECK(d.startInitialize({ResetKind::NONE},budget(),t).inProgress());
        CHECK(drain(d,b,t).ok()); take(d,t);
        CHECK(d.eeeSnapshot().rxClock==prior && b.mmd3[0]==0x0140);
        CHECK(writes(b,frames,3,0)==(prior==PcsRxClock::RETAIN ? 0U : 1U));
      }
    }
    for (bool leader : {true,false}) {
      // The observed role must cost no extra MDIO frames.
      std::array<Wire,39> reference{};
      for (bool declared : {true,false}) {
        Controller b; Driver d; p22RmiiClock(d,b,leader,declared,leader);
        OperationToken t;
        CHECK(d.startInitialize(stop,budget(),t).inProgress());
        CHECK(drain(d,b,t).ok() && take(d,t).persistentRestored);
        CHECK(b.hard==(reset==ResetKind::HARD ? 1U : 0U) && b.frames==(b.hard ? 39U : 26U));
        CHECK(b.mmd3[0]==0x0540 && writes(b,0,3,0)==1);
        const auto write=findWrite(b,0,3,0,0x0540);
        CHECK(write>=4 && write+5==b.frames);
        literalMmd(b,write-4,3,0,FrameKind::READ);
        literalMmd(b,write+1,3,0,FrameKind::READ);
        const auto observed=d.eeeSnapshot();
        CHECK(observed.rxClock==PcsRxClock::STOPPABLE && observed.pcsControlValid && observed.pcsControl==0x0540);
        for (unsigned i=0; i<b.frames && i<reference.size(); ++i) {
          const auto& f=b.trace[i];
          if (declared) { reference[i]=f; }
          else {
            const auto& expected=reference[i];
            CHECK(f.kind==expected.kind && f.reg==expected.reg && f.value==expected.value &&
                  f.target==expected.target && f.devad==expected.devad);
          }
        }
      }
    }
  }
  for (unsigned fault=0; fault<5; ++fault) {
    Controller b; Driver d; p22RmiiClock(d,b,false,false,false);
    OperationToken t;
    InitializeOptions request{ResetKind::HARD,FunctionalMode::RETAIN,PcsRxClock::STOPPABLE};
    if (fault==0) { b.failFrame=5; } // First SOR1 data read after identity.
    if (fault==1) { b.ext[0x0467]=0x0DF3; } // Reserved RGMII with XI_50.
    if (fault==2) { b.mmd3[0]=0x8140; } // Active PCS reset cannot be overwritten.
    if (fault==4) { b.ext[0x0467]=0x0FC3; } // Valid MII straps on an RMII board.
    if (fault==3) {
      request.rxClock=PcsRxClock::CONTINUOUS;
      request.reset=ResetKind::NONE;
      CHECK(d.startInitialize(request,budget(),t).inProgress() && drain(d,b,t).ok()); take(d,t);
      b.p22RmiiSor=0x0FE3; // A follower before HARD, a leader afterwards.
      request={ResetKind::HARD,FunctionalMode::RETAIN,PcsRxClock::STOPPABLE};
    }
    const auto first=b.frames;
    CHECK(d.startInitialize(request,budget(64),t).inProgress());
    const auto status=drain(d,b,t);
    const auto result=take(d,t);
    CHECK(writes(b,first,3,0)==0 && b.hard==(fault==3 ? 1U : 0U));
    if (fault==0) { CHECK(status.is(Err::MDIO_TIMEOUT) && b.trace[5].target==0x0467); }
    if (fault==1 || fault==4) { CHECK(status.is(Err::CONFIG_MISMATCH)); }
    if (fault==2) { CHECK(status.is(Err::OPERATION_TIMEOUT) && b.mmd3[0]==0x8140); }
    if (fault!=3) { CHECK(d.eeeSnapshot().rxClock==PcsRxClock::STOPPABLE); }
    if (fault==3) {
      CHECK(status.is(Err::INVALID_CONFIG) && result.commandAccepted && result.cleanupOwed);
      CHECK(d.eeeSnapshot().rxClock==PcsRxClock::CONTINUOUS && b.mmd3[0]==0x0140);
      CHECK(d.startInitialize({ResetKind::HARD},budget(),t).inProgress());
      CHECK(drain(d,b,t).ok() && take(d,t).persistentRestored);
      CHECK(d.eeeSnapshot().rxClock==PcsRxClock::CONTINUOUS && b.mmd3[0]==0x0140);
    }
  }
}

void p22Eee() {
  for (const auto part : {Variant::DP83822I, Variant::DP83822H, Variant::DP83822IF, Variant::DP83822HF}) {
    test::declaredVariant=part;
    p22ClockGrants();
    p22ClockRecovery();
    p22ClockRollback();
    p22ClockRetryLeader();
    p22ComplianceUncheckedClock();
    p22VerifyUncheckedClock();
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

// Included by the interrupt suite to use its literal four-grade controller,
// FIFO model, indirect selector trace and deterministic failed-frame cuts.
void p22InterfaceTransitions() {
  using Boot = Dp83822BootInterface;
  const auto entry = [](Controller& b, Driver& d) {
    auto c = b.config();
    c.dp83822BootInterface = Boot::RGMII_25MHZ;
    c.interface = MacInterface::RMII;
    c.rmiiClock = RmiiClock::LEADER_25MHZ;
    c.dp83822TransitionAdmitted = true;
    b.words[23] = 0x1E4D;
    b.ext[0x0462] = 0x0063;
    CHECK(d.bind(c).ok());
  };
  p22Interface = MacInterface::RGMII;
  const auto run = [](Controller& b, Driver& d, ResetKind kind) {
    OperationToken token;
    CHECK(d.startInitialize({kind},budget(),token).inProgress());
    drain(d,b,token);
    return take(d,token);
  };
  constexpr unsigned before = 17;
  {
    Controller b; Driver d; entry(b,d);
    const auto first=run(b,d,ResetKind::NONE);
    CHECK(first.status.ok());
    CHECK(d.isInitialized() && b.words[23] == 0x1C61 && b.ext[0x0462] == 0x4363);
    CHECK(d.interfaceSnapshot().savedIoctrl1==0x0063);
    auto other=clockProfile(MacInterface::RMII);
    other.gpioClock[2]=Dp83822ClockSource::XI; other.clockPinGrants=4;
    const auto originalCalls=b.calls, originalClocks=b.clocks;
    InterfaceResult denied;
    CHECK(d.configureInterface(other,denied,{1000000,128}).is(Err::INVALID_CONFIG));
    CHECK(b.calls==originalCalls && b.clocks==originalClocks);
    CHECK(b.frames == before+26);
    const auto wire = [&](unsigned index, FrameKind kind, uint8_t reg, uint16_t value) {
      const auto& f = b.trace[before+index];
      CHECK(f.kind == kind && f.reg == reg && f.value == value);
    };
    const auto rd=FrameKind::READ, wr=FrameKind::WRITE;
    const auto select = [&](unsigned at,uint16_t address) {
      wire(at,wr,13,31); wire(at+1,wr,14,address); wire(at+2,wr,13,0x401F);
    };
    wire(0,rd,23,0); select(1,0x0462); wire(4,rd,14,0);
    select(5,0x0017); wire(8,rd,14,0); wire(9,wr,14,0x1C61);
    select(10,0x0462); wire(13,wr,14,0x4300); wire(14,wr,31,0x4000);
    wire(15,rd,31,0); select(16,0x0462); wire(19,rd,14,0); wire(20,wr,14,0x4363);
    select(21,0x0462); wire(24,rd,14,0); wire(25,rd,23,0);
    const auto s=d.evidenceSnapshot().samples[static_cast<unsigned>(EvidenceSource::RCSR)];
    CHECK((s.eventBits & 0x000C)==0x000C);
    OperationToken token; const auto mutations = b.mutations;
    CHECK(d.startVerify(budget(),token).inProgress());
    CHECK(drain(d,b,token).ok() && take(d,token).persistentRestored && b.mutations==mutations);
    CHECK(run(b,d,ResetKind::RESTART).status.ok() && b.mutations==mutations+1);
    const unsigned hardStart=b.frames;
    CHECK(run(b,d,ResetKind::HARD).status.ok() && b.hard==1 && b.ext[0x0462]==0x4300);
    unsigned muxWrites=0;
    for (unsigned i=hardStart;i<b.frames;++i) {
      if (b.trace[i].kind==FrameKind::WRITE && b.trace[i].target==0x0462) {
        CHECK(b.trace[i].value==0x4300); ++muxWrites;
      }
    }
    CHECK(muxWrites==2); // Whole recipe and masked restore of the zero strap-loaded lower function.
  }
  // Each cut includes the selector frames, guarded RCSR write, literal, W1S
  // restart, lower replay and both readbacks. Reuse requires a separate owner
  // decision. Only an ambiguous restart command needs a new HARD baseline.
  for (unsigned cut=0;cut<26;++cut) for (bool accepted : {false,true}) {
    Controller b; Driver d; entry(b,d);
    b.failFrame=static_cast<int>(before+cut); b.acceptedFailure=accepted;
    const auto r=run(b,d,ResetKind::NONE);
    CHECK(r.status.is(Err::MDIO_TIMEOUT) && !r.persistentRestored && !d.isInitialized());
    CHECK(r.cleanupOwed == (cut>9 || (cut==9 && accepted)));
    const auto view = d.interfaceSnapshot();
    if (cut == 9 && accepted) {
      CHECK(!(view.validMask & 0x0020) && !view.modeValid && view.raw[5] == 0x1E41);
    }
    if ((cut == 13 || cut == 20) && accepted) {
      CHECK(!(view.validMask & 0x0400) && view.savedIoctrl1 == 0x0063);
      CHECK(view.raw[10] == (cut == 13 ? 0x0063 : 0x4300));
    }
    b.failFrame=-1;
    if (cut==14 && accepted) {
      OperationToken token{991}; const auto calls=b.calls, clocks=b.clocks;
      CHECK(d.startInitialize({ResetKind::NONE},budget(),token).is(Err::BUSY));
      CHECK(token.value==991 && b.calls==calls && b.clocks==clocks);
      CHECK(run(b,d,ResetKind::HARD).status.ok());
    } else { CHECK(run(b,d,ResetKind::NONE).status.ok()); }
    CHECK(d.isInitialized() && b.ext[0x0462]==0x4363);
    if (cut>=15) {
      unsigned starts=0;
      for (unsigned i=0;i<b.frames;++i) {
        if (b.trace[i].kind==FrameKind::WRITE && b.trace[i].reg==31 && b.trace[i].value==0x4000) ++starts;
      }
      CHECK(starts==1);
    }
  }
  {
    Controller b; Driver d; entry(b,d);
    CHECK(run(b,d,ResetKind::NONE).status.ok());
    b.words[23] ^= 0x0080;
    MacInterface mode{};
    CHECK(d.readDp83822Interface(mode,{1000000,1}).ok() && mode==MacInterface::RMII);
    CHECK(!d.isInitialized() && d.interfaceSnapshot().modeValid);
    const auto writes=b.mutations;
    CHECK(run(b,d,ResetKind::NONE).status.ok() && b.mutations==writes+1);
    OperationToken verify;
    CHECK(d.startVerify(budget(),verify).inProgress() && drain(d,b,verify).ok());
    CHECK(take(d,verify).persistentRestored && b.ext[0x0462]==0x4363);
    // A fresh bit-5 edge saves the current external route, even after a
    // previous edge and a separate correction that only changed the role.
    b.words[23]=0x0241; b.ext[0x0462]=0x0013;
    CHECK(d.invalidateDeviceState(InvalidationReason::AMBIGUOUS_MUTATION).ok());
    CHECK(run(b,d,ResetKind::NONE).status.ok());
    CHECK(b.ext[0x0462]==0x4313 && d.interfaceSnapshot().savedIoctrl1==0x0013);
    // The last valid read disproves the route even if its lock release fails.
    CHECK(d.startVerify(budget(),verify).inProgress());
    b.ext[0x0462]=0x2113;
    for (unsigned i=0;i<32;++i) {
      const auto first=b.frames;
      const auto status=poll(d,b,verify);
      if (!status.inProgress()) { break; }
      if (b.frames>first && b.trace[first].reg==23) { b.releaseCall=static_cast<int>(b.calls); }
    }
    const auto failed=take(d,verify);
    CHECK(failed.status.is(Err::MDIO_ERROR) && failed.failingBatch.release.is(Err::MDIO_ERROR));
    CHECK(failed.mismatch.valid && failed.mismatch.observed==0x2113 && !d.isInitialized());
    b.ext[0x0462]=0x4313;
    CHECK(run(b,d,ResetKind::NONE).status.ok());
    auto gpio=clockProfile(MacInterface::RMII);
    gpio.gpioClock[0]=Dp83822ClockSource::XI; gpio.clockPinGrants=1;
    b.ext[0x0462]=0x2113;
    InterfaceResult guarded;
    CHECK(d.configureInterface(gpio,guarded,{1000000,100}).is(Err::CONFIG_MISMATCH));
    CHECK(guarded.mismatch.registerAddress==0x0462 && guarded.mismatch.mask==0x7700);
    CHECK(b.ext[0x0462]==0x2113 && !d.isInitialized());
  }
  {
    Controller b; Driver d; entry(b,d);
    b.failFrame=before+10;
    CHECK(!run(b,d,ResetKind::NONE).status.ok() && d.interfaceSnapshot().modeRecipePending);
    b.failFrame=-1;
    OperationToken t;
    const auto preflightEnd=b.frames+before+5;
    CHECK(d.startInitialize({ResetKind::NONE},budget(),t).inProgress());
    while (b.frames<preflightEnd) { CHECK(poll(d,b,t).inProgress()); }
    b.now=1000000-48;
    CHECK(drain(d,b,t).is(Err::OPERATION_TIMEOUT));
    CHECK(take(d,t).cleanupOwed && b.frames==preflightEnd && b.ext[0x0462]==0x0063);
  }
  {
    Controller b; Driver d; entry(b,d);
    OperationToken t; CHECK(d.startInitialize({ResetKind::NONE},budget(),t).inProgress());
    for (unsigned n=0;n<16 && b.frames<before+5;++n) {
      if (!poll(d,b,t).inProgress()) break;
    }
    CHECK(b.frames==before+5);
    b.words[23]^=0x0200;
    CHECK(drain(d,b,t).is(Err::CONFIG_MISMATCH));
    const auto result=take(d,t);
    CHECK(result.mismatch.registerAddress==0x0017 && result.mismatch.mask==0x02A0);
    CHECK(!result.mutationPossible && b.mutations==0);
  }
  for (unsigned corruption : {24U,25U}) {
    Controller b; Driver d; entry(b,d);
    b.corruptFrame=static_cast<int>(before+corruption); b.corruptMask=corruption==24U?0x10U:0x20U;
    const auto result=run(b,d,ResetKind::NONE);
    CHECK(result.status.is(Err::CONFIG_MISMATCH) && result.cleanupOwed && result.mismatch.valid);
    CHECK(result.mismatch.registerAddress==(corruption==24U?0x0462:0x0017));
    b.corruptFrame=-1;
    CHECK(run(b,d,ResetKind::NONE).status.ok());
  }
  {
    Controller b; Driver d; entry(b,d);
    OperationToken t; CHECK(d.startInitialize({ResetKind::NONE},budget(before+25),t).inProgress());
    CHECK(drain(d,b,t).is(Err::OPERATION_TIMEOUT) && b.frames==before);
    CHECK(!take(d,t).mutationPossible);
    b.ext[0x0462]=0x2163;
    const auto result=run(b,d,ResetKind::NONE);
    CHECK(result.status.is(Err::CONFIG_MISMATCH) && !result.mutationPossible && result.mismatch.registerAddress==0x0462);
  }
  {
    Controller b; Driver d; entry(b,d);
    OperationToken t; CHECK(d.startInitialize({ResetKind::NONE},budget(),t).inProgress());
    for (unsigned n=0;n<24 && b.frames<before+15;++n) {
      if (!poll(d,b,t).inProgress()) break;
    }
    CHECK(b.frames==before+15);
    const auto wait=d.operationSnapshot();
    CHECK(wait.nextPollValid && wait.nextPollAtUs==b.now+11 && !b.locked);
    CHECK(d.cancel(t).ok());
    CHECK(take(d,t).cleanupOwed && d.interfaceSnapshot().modeRecipePending);
    CHECK(run(b,d,ResetKind::NONE).status.ok() && b.ext[0x0462]==0x4363);
  }
  {
    Controller b; Driver d; entry(b,d);
    OperationToken t;
    auto limited=budget(); limited.maxStalledPolls=3;
    CHECK(d.startInitialize({ResetKind::NONE},limited,t).inProgress());
    for (unsigned n=0;n<24 && b.frames<before+15;++n) {
      if (!poll(d,b,t).inProgress()) break;
    }
    const auto hold=b.calls;
    Status status=Status::Error(Err::IN_PROGRESS,"Waiting");
    for (unsigned n=0;n<5 && status.inProgress();++n) status=d.pollOperation(t);
    CHECK(status.is(Err::OPERATION_TIMEOUT) && b.calls==hold);
    CHECK(take(d,t).cleanupOwed && d.interfaceSnapshot().modeRestartAccepted);
    CHECK(run(b,d,ResetKind::NONE).status.ok());
  }
  // Terminal release failure after a completed restart retains acceptance.
  // Use a good trace to locate the callback without depending on reset dispatch.
  {
    Controller reference; Driver d1; entry(reference,d1); CHECK(run(reference,d1,ResetKind::NONE).status.ok());
    unsigned restartCall=0;
    while (restartCall<reference.calls && reference.callFirst[restartCall]!=before+14U) ++restartCall;
    CHECK(restartCall<reference.calls);
    Controller b; Driver d; entry(b,d); b.releaseCall=static_cast<int>(restartCall);
    const auto result=run(b,d,ResetKind::NONE);
    CHECK(result.status.is(Err::MDIO_ERROR) && result.cleanupOwed && result.failingBatch.release.is(Err::MDIO_ERROR));
    CHECK(result.interfaceState.modeRestartAccepted && !result.interfaceState.modeRestartUncertain);
    CHECK(b.frames==before+15 && b.ext[0x0462]==0x4300);
  }
  // A board-owned lower route is restored even when HARD relatches zero.
  {
    p22Interface=MacInterface::MII;
    Controller b; Driver d; auto c=b.config();
    c.interface=MacInterface::RMII; c.rmiiClock=RmiiClock::LEADER_25MHZ;
    c.dp83822BootInterface=Boot::MII_25MHZ; c.dp83822TransitionAdmitted=true;
    c.dp83822Ioctrl1OwnedMask=0x77; c.dp83822Ioctrl1OwnedValue=0x63;
    b.words[23]=0x0041;
    CHECK(d.bind(c).ok() && run(b,d,ResetKind::NONE).status.ok());
    CHECK(d.interfaceSnapshot().savedIoctrl1==0 && b.ext[0x0462]==0x4363);
    b.enhancedMii=true; // HARD fixture reloads a clear RMII_EN.
    CHECK(run(b,d,ResetKind::HARD).status.ok() && b.hard==1);
    CHECK(d.interfaceSnapshot().savedIoctrl1==0 && b.ext[0x0462]==0x4363);
  }
  {
    // Leave an unowned default intact during entry. Apply the non-MII 200 ns
    // policy with the MAC still stopped, then restore it after relatching straps.
    p22Interface=MacInterface::RGMII;
    Controller b; Driver d; entry(b,d);
    b.ext[0x456]=0xA008;
    CHECK(run(b,d,ResetKind::NONE).status.ok() && b.ext[0x456]==0xA008);
    auto settings=clockProfile(MacInterface::RMII);
    settings.dp83822CompatibilityOwned=true;
    settings.shortIpg=true;
    InterfaceResult result;
    const auto calls=b.calls;
    CHECK(d.configureInterface(settings,result,{1000000,72}).is(Err::INVALID_CONFIG) && b.calls==calls);
    settings.shortIpg=false;
    CHECK(d.configureInterface(settings,result,{1000000,72}).ok() && b.ext[0x456]==0xA000);
    CHECK(run(b,d,ResetKind::HARD).persistentRestored && !(b.ext[0x456]&8U));
  }
  // Four-bit mode changes need only the RCSR write. If RGMII superseded
  // already-set RMII_EN, releasing RGMII does not create a rising RMII edge.
  for (auto target : {MacInterface::MII,MacInterface::RGMII,MacInterface::RMII}) {
    p22Interface=target==MacInterface::RGMII ? MacInterface::MII : MacInterface::RGMII;
    Controller b; Driver d; auto c=b.config();
    c.dp83822BootInterface=p22Interface==MacInterface::MII ? Boot::MII_25MHZ : Boot::RGMII_25MHZ;
    c.dp83822TransitionAdmitted=true; c.interface=target; c.rmiiClock=RmiiClock::LEADER_25MHZ;
    b.words[23]=p22Interface==MacInterface::MII ? 0x0041 : (target==MacInterface::RMII ? 0x0261 : 0x0241);
    b.ext[0x0462]=0x0063;
    CHECK(d.bind(c).ok() && run(b,d,ResetKind::NONE).status.ok());
    CHECK(d.interfaceSnapshot().observedInterface==target && b.mutations==1 && b.ext[0x0462]==0x0063);
  }
  {
    p22Interface=MacInterface::RMII;
    Controller b; Driver d; auto c=b.config();
    c.interface=MacInterface::MII; c.rmiiClock=RmiiClock::LEADER_25MHZ;
    c.dp83822BootInterface=Boot::RMII_LEADER_25MHZ; c.dp83822TransitionAdmitted=true;
    c.dp83822Ioctrl1OwnedMask=0x77; c.dp83822Ioctrl1OwnedValue=0x63;
    b.words[23]=0x0061; b.ext[0x0462]=0x4363;
    CHECK(d.bind(c).ok() && run(b,d,ResetKind::NONE).persistentRestored);
    const auto failed=run(b,d,ResetKind::HARD);
    CHECK(failed.status.is(Err::CONFIG_MISMATCH) && !failed.persistentRestored && !d.isInitialized());
    CHECK(failed.mismatch.valid && failed.mismatch.mask==0x77 && failed.mismatch.expected==0x63);
    CHECK((b.words[23]&0x0020) && b.ext[0x0462]==0);
    b.ext[0x0462]=0x0063; // The external owner re-establishes its required fields.
    CHECK(run(b,d,ResetKind::NONE).persistentRestored && b.ext[0x0462]==0x0063);
  }
  // Strapped RMII runs without the enabling recipe. Leaving it via either
  // mode bit preserves both GPIO clock selectors and restores the data mux.
  for (auto target : {MacInterface::MII,MacInterface::RGMII,MacInterface::RMII}) {
    p22Interface=MacInterface::RMII; Controller b; Driver d;
    auto c=b.config(); c.interface=target; c.dp83822TransitionAdmitted=true;
    c.dp83822BootInterface=Boot::RMII_LEADER_25MHZ; c.rmiiClock=RmiiClock::LEADER_25MHZ;
    b.words[23]=0x006D; b.ext[0x0462]=0x4363; CHECK(d.bind(c).ok());
    CHECK(run(b,d,ResetKind::NONE).status.ok());
    CHECK(d.interfaceSnapshot().observedInterface==target);
    CHECK(b.words[23]==(target==MacInterface::MII?0x0041:target==MacInterface::RGMII?0x0261:0x0061));
    CHECK(b.ext[0x0462]==(target==MacInterface::RMII?0x4363:0x4063));
    CHECK(b.mutations==(target==MacInterface::RMII?0U:3U));
    if (target!=MacInterface::RMII) {
      Driver rejected;
      c.dp83822Ioctrl1OwnedMask=0x0700; c.dp83822Ioctrl1OwnedValue=0x0300;
      const auto calls=b.calls, clocks=b.clocks;
      CHECK(!rejected.bind(c).ok() && b.calls==calls && b.clocks==clocks);
    }
  }
  // Both exits use a five-frame mux RMW before restart. Interrupt each
  // selector, data and verification frame on this distinct 22-frame path.
  for (auto target : {MacInterface::MII, MacInterface::RGMII}) {
    for (unsigned cut=0; cut<22; ++cut) for (bool accepted : {false,true}) {
      p22Interface=MacInterface::RMII;
      Controller b; Driver d; auto c=b.config();
      c.dp83822BootInterface=Boot::RMII_LEADER_25MHZ; c.dp83822TransitionAdmitted=true;
      c.interface=target; c.rmiiClock=RmiiClock::LEADER_25MHZ;
      b.words[23]=0x0061; b.ext[0x0462]=0x4363;
      CHECK(d.bind(c).ok());
      b.failFrame=static_cast<int>(before+cut); b.acceptedFailure=accepted;
      const auto failed=run(b,d,ResetKind::NONE);
      CHECK(failed.status.is(Err::MDIO_TIMEOUT) && !failed.persistentRestored && !d.isInitialized());
      CHECK(failed.cleanupOwed==(cut>9 || (cut==9 && accepted)) && !b.locked);
      b.failFrame=-1;
      const bool hard=cut==15 && accepted;
      if (hard) {
        OperationToken t{987};
        const auto calls=b.calls;
        CHECK(d.startInitialize({ResetKind::NONE},budget(),t).is(Err::BUSY));
        CHECK(t.value==987 && b.calls==calls);
      }
      CHECK(run(b,d,hard ? ResetKind::HARD : ResetKind::NONE).persistentRestored);
      CHECK(b.ext[0x0462]==(hard ? 0 : 0x4063) && d.interfaceSnapshot().observedInterface==target);
    }
  }
  p22Interface=MacInterface::MII;
}

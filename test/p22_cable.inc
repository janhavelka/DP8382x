// SNLS505H/253 literal vectors. The shared fake executes every indirect
// selector and target frame, and records each attempted data write.
bool p22Ready(Driver& d, Controller& b, Variant grade, unsigned role, bool fiberBoot=false) {
  b.p22=true; b.id2=0xA240;
  const uint16_t straps[]={0x0FC3,0x0FE3,0x0FF3,0x0DC3};
  const uint16_t interfaces[]={0x0041,0x0061,0x00E1,0x0241};
  b.p22Sor=fiberBoot ? 0x0BC3 : straps[role]; b.p22Rcsr=interfaces[role];
  if (fiberBoot) { b.p22BootCr2=0x4082; }
  b.defaults();
  auto c=b.config(); c.variant=grade; c.dp83822Led1Mode=1;
  if (fiberBoot) { c.dp83822BootMedium=Dp83822BootMedium::FIBER; }
  c.interface=role==0?MacInterface::MII:role==3?MacInterface::RGMII:MacInterface::RMII;
  c.rmiiClock=role==1?RmiiClock::LEADER_25MHZ:role==2?RmiiClock::FOLLOWER_50MHZ:RmiiClock::UNSPECIFIED;
  CHECK(d.bind(c).ok());
  OperationToken t;
  CHECK(d.startInitialize({ResetKind::NONE},allowance(),t).inProgress());
  const auto init=drain(d,b,t);
  if (!init.ok()) { std::fprintf(stderr,"Cable fixture init: %s (%d), role %u\n",init.msg,init.detail,role); CHECK(false); return false; }
  take(d,t); LinkSettings profile; profile.advertisement.technologyMask=8;
  CHECK(d.startConfigure(profile,allowance(),t).inProgress());
  const auto configured=drain(d,b,t);
  if (!configured.ok()) { std::fprintf(stderr,"Cable fixture profile: %s (%d)\n",configured.msg,configured.detail); CHECK(false); return false; }
  take(d,t);
  b.ext[0x170]=0x8A52; b.ext[0x171]=0x9801; b.ext[0x173]=0xABDE; b.ext[0x177]=0xE1FE;
  const uint16_t results[]={0x0C33,0x4142,0x4543,0x4746,0x4948,0xFF91,0x8CA2,0xA584,0xA7A6,0xA9A8,0x8868};
  for (unsigned i=0;i<11;++i) { b.ext[0x180+i]=results[i]; }
  return true;
}

Dp83822TdrOptions tdrOptions() {
  Dp83822TdrOptions options; options.maintenanceAdmitted=options.peerQuiet=true; return options;
}

void p22TransferFailures(bool alcd, bool automatic) {
  Controller reference; Driver expected;
  if (!p22Ready(expected,reference,Variant::DP83822I,0)) { return; }
  auto options=tdrOptions(); options.autorun=automatic;
  const auto begin=[&](Driver& d,Controller& b,OperationToken& t) {
    b.words[16]=(alcd || automatic)?1:0;
    return alcd?d.startDp83822Alcd(true,allowance(),t):d.startDp83822Tdr(options,allowance(),t);
  };
  const unsigned origin=reference.frames;
  OperationToken t;
  CHECK(begin(expected,reference,t).inProgress() && drain(expected,reference,t).ok()); take(expected,t);
  unsigned length=reference.frames-origin;
  for (unsigned i=0;i<length;++i) {
    Controller b; Driver d; if (!p22Ready(d,b,Variant::DP83822I,0)) { return; }
    CHECK(begin(d,b,t).inProgress());
    const unsigned before=b.frames;
    b.failFrame=static_cast<int>(before+i);
    const auto error=drain(d,b,t);
    CHECK(error.is(Err::MDIO_TIMEOUT) && error.detail==-25025);
    const auto r=take(d,t); const auto actual=d.dp83822CableSnapshot();
    CHECK(b.frames==before+i+1 && !actual.fresh);
    uint16_t valid=0; bool pga=false,fagc=false, mutated=false;
    for (unsigned j=0;j<=i;++j) {
      const auto& frame=reference.trace[origin+j];
      if (frame.kind==FrameKind::WRITE && frame.reg!=13 && frame.target!=14) { mutated=true; }
      if (j!=i && frame.kind==FrameKind::READ) {
        if (frame.target>=0x0180 && frame.target<=0x018A) { valid|=static_cast<uint16_t>(1U<<(frame.target-0x180)); }
        pga|=frame.target==0x215; fagc|=frame.target==0x21D;
      }
    }
    CHECK(actual.validMask==valid && actual.pgaValid==pga && actual.fagcValid==fagc);
    CHECK(r.temporaryMayBeActive==mutated && r.cleanupOwed==mutated);
    if (mutated) {
      CHECK(d.stopCableTest(allowance(),t).inProgress() && drain(d,b,t).ok());
      const auto restart=take(d,t); CHECK(restart.persistentRestored && !restart.cleanupOwed && b.hardResets==1);
    }
  }
}

// SNLS505H tables 8-11/30. Every HARD relatches FX, including a retry
// after the previous stop lost a frame before returning to copper.
void p22FiberBootStop(Variant grade) {
  const auto measure=[grade](Driver& d, Controller& b) {
    if (!p22Ready(d,b,grade,0,true)) { return false; }
    OperationToken t;
    CHECK(b.words[10]==0x00C2); // Robust crossover also sets fast parallel detection.
    CHECK(d.startDp83822Tdr(tdrOptions(),allowance(),t).inProgress());
    CHECK(drain(d,b,t).ok());
    const auto result=take(d,t);
    CHECK(result.cable.complete && result.cleanupOwed && d.dp83822CableSnapshot().fresh);
    return result.status.ok();
  };
  const auto restore=[](Driver& d, Controller& b, unsigned& hard, unsigned& readback) {
    const auto first=b.frames, resets=b.hardResets;
    const auto t=stop(d,b);
    const auto status=drain(d,b,t);
    const auto result=take(d,t);
    if (!status.ok()) { std::fprintf(stderr,"FX boot TDR stop: %s (%d)\n",status.msg,status.detail); }
    CHECK(status.ok() && result.persistentRestored && !result.cleanupOwed && !result.mismatch.valid);
    CHECK(d.isInitialized() && !d.operationSnapshot().cleanupOwed && b.hardResets==resets+1);
    unsigned selections=0;
    hard=readback=b.frames;
    for (unsigned i=first; i<b.frames; ++i) {
      const auto& f=b.trace[i];
      if (f.kind!=FrameKind::WRITE) { continue; }
      if (f.reg==31 && f.value==0x8000) { hard=i; }
      if (f.reg!=10 || f.value!=0x0082) { continue; }
      ++selections;
      CHECK(i>hard && i+1<b.frames);
      if (i<=hard || i+1>=b.frames) { return; }
      const auto& before=b.trace[i-1];
      const auto& after=b.trace[i+1];
      CHECK(before.kind==FrameKind::READ && before.reg==10 && before.value==0x4082);
      CHECK(after.kind==FrameKind::READ && after.reg==10 && after.value==0x0082);
      readback=i+1;
    }
    CHECK(selections==1);
    if (!status.ok() || selections!=1) { return; }
    // The HARD defaults differ from all six restored words. Check actual
    // writes and subsequent reads, excluding the RMW prerequisite reads.
    const uint16_t targets[]={4,0,0x0170,0x0171,0x0173,0x0177};
    const uint16_t values[]={0x0101,0x1000,0x0200,0x0001,0xAB00,0x0100};
    for (unsigned field=0; field<6; ++field) {
      bool written=false, verified=false;
      for (unsigned i=readback+1; i<b.frames; ++i) {
        const auto& f=b.trace[i];
        if (f.target!=targets[field]) { continue; }
        if (f.kind==FrameKind::WRITE) {
          written=f.value==(field==1 ? 0x1200 : values[field]);
          verified=false;
        } else if (written) { verified=f.value==values[field]; }
      }
      CHECK(written && verified);
    }
    CHECK(b.words[10]==0x00C2 && d.settingsSnapshot().trust==ConfigurationTrust::VERIFIED);
    OperationToken next;
    CHECK(d.startConfigure(d.settingsSnapshot().desired,allowance(),next).inProgress());
    CHECK(drain(d,b,next).ok()); take(d,next);
    hard-=first; readback-=first;
  };
  unsigned hard=0, readback=0;
  {
    Controller b; Driver d;
    if (!measure(d,b)) { return; }
    restore(d,b,hard,readback);
    if (!d.isInitialized() || readback<=hard) { return; }
  }
  for (unsigned cut=hard; cut<=readback; ++cut) {
    Controller b; Driver d;
    if (!measure(d,b)) { return; }
    b.failFrame=static_cast<int>(b.frames+cut);
    const auto t=stop(d,b);
    CHECK(drain(d,b,t).is(Err::MDIO_TIMEOUT));
    const auto failed=take(d,t);
    CHECK(failed.cleanupOwed && !failed.persistentRestored);
    if (cut<readback-1) { CHECK(b.words[10]==0x4082); }
    unsigned retryHard, retryReadback;
    restore(d,b,retryHard,retryReadback);
  }
  for (unsigned fault=0; fault<3; ++fault) {
    Controller b; Driver d;
    if (!measure(d,b)) { return; }
    if (fault==0) { b.p22BootCr2=0x0082; }
    if (fault==1) { b.corruptFrame=static_cast<int>(b.frames+readback); b.corruptMask=0x4000; }
    if (fault==2) { b.p22Sor=0x0FC3; }
    const auto t=stop(d,b);
    CHECK(drain(d,b,t).is(Err::CONFIG_MISMATCH));
    const auto result=take(d,t);
    CHECK(result.cleanupOwed && !result.persistentRestored && b.hardResets==1);
    if (fault==1) { CHECK(result.mismatch.valid && result.mismatch.registerAddress==10); }
  }
}

void p22Cable() {
  for (auto grade : {Variant::DP83822IF,Variant::DP83822HF}) { p22FiberBootStop(grade); }
  for (auto grade : {Variant::DP83822I,Variant::DP83822H,Variant::DP83822IF,Variant::DP83822HF}) {
    for (unsigned role=0;role<4;++role) {
      Controller b; Driver d; if (!p22Ready(d,b,grade,role)) { return; }
      const auto first=b.writeCount;
      OperationToken t{999}; auto opts=tdrOptions(); opts.averaging=6; opts.crossDisable=(role%2==0);
      CHECK(d.startDp83822Tdr(opts,allowance(),t).inProgress());
      CHECK(drain(d,b,t).ok()); CHECK(take(d,t).cleanupOwed);
      const uint16_t addr[]={0x170,0x171,0x173,0x177,0x1E};
      const uint16_t data[]={static_cast<uint16_t>(opts.crossDisable ? 0xCE52 : 0x8E52),0x980C,0xFFDE,0xF8FE,0x8000};
      CHECK(b.writeCount==first+5);
      for (unsigned i=0;i<5;++i) { CHECK(b.writes[first+i].address==addr[i] && b.writes[first+i].value==data[i]); }
      const auto calls=b.calls, clocks=b.clocks; const auto s=d.dp83822CableSnapshot();
      CHECK(s.fresh && s.commandAccepted && s.busyObserved && s.validMask==0x7FF && s.sessionToken==t.value);
      CHECK(b.calls==calls && b.clocks==clocks);
      Dp83822Peak p;
      CHECK(decodeDp83822Peak(s,false,1,p).ok() && p.location==0x33 && p.amplitude==0x11 && p.negative);
      CHECK(p.estimateValid && std::abs(p.metres-36.31)<0.01 && p.crossValid==!opts.crossDisable && p.crossed==p.crossValid && p.excess);
      CHECK(decodeDp83822Peak(s,false,2,p).ok() && !p.estimateValid && p.location==0x0C && p.amplitude==0x7F);
      CHECK(decodeDp83822Peak(s,false,4,p).ok() && !p.estimateValid && p.amplitude==0x0C);
      CHECK(decodeDp83822Peak(s,false,5,p).ok() && p.location==0x43 && p.amplitude==4 && p.negative);
      CHECK(decodeDp83822Peak(s,true,1,p).ok() && p.location==0x45 && p.amplitude==0x25 && p.negative && !p.crossed && !p.excess);
      CHECK(!decodeDp83822Peak(s,true,6,p).ok());
      CHECK(d.stopCableTest(allowance(),t).inProgress());
      const auto stopped=drain(d,b,t); CHECK(stopped.ok());
      CHECK(take(d,t).persistentRestored && !d.operationSnapshot().cleanupOwed && b.hardResets==1);
      CHECK((b.ext[0x170]&0x7700U)==0x0200 && (b.ext[0x171]&15)==1 &&
            (b.ext[0x173]&0xFF00U)==0xAB00 && (b.ext[0x177]&0x1F00U)==0x0100);
    }
  }
  for (unsigned scenario=0;scenario<8;++scenario) {
    Controller b; Driver d; if (!p22Ready(d,b,Variant::DP83822H,0)) { return; }
    OperationToken t{999}; auto opts=tdrOptions(); const auto startWrites=b.writeCount;
    if (scenario<3) {
      opts.autorun=true; b.words[16]=1; b.missBusy=scenario==1; b.cableFail=scenario==2;
      CHECK(d.startDp83822Tdr(opts,allowance(240),t).inProgress()); const auto status=drain(d,b,t);
      take(d,t); const auto s=d.dp83822CableSnapshot();
      CHECK(s.commandAccepted && s.linkUpObserved && s.linkDropObserved && !b.triggers);
      CHECK(s.busyObserved==!b.missBusy && s.fresh==(scenario==0));
      CHECK(scenario==0?status.ok():scenario==1?status.is(Err::OPERATION_TIMEOUT):status.is(Err::RESULT_NOT_AVAILABLE));
    } else {
      b.words[16]=scenario==4?0:1; b.missBusy=scenario==5; b.loseLink=scenario==6; b.transientLoss=scenario==7;
      b.ext[0x215]=0xABC6; b.ext[0x21D]=0xDACB;
      CHECK(d.startDp83822Alcd(true,allowance(180),t).inProgress()); const auto status=drain(d,b,t);
      const auto r=take(d,t); const auto s=d.dp83822CableSnapshot();
      if (scenario==4) { CHECK(!status.ok() && b.writeCount==startWrites && !s.commandPossible && !r.cleanupOwed); }
      else if (scenario==5) { CHECK(status.is(Err::OPERATION_TIMEOUT) && !s.busyObserved && !s.fresh && r.cleanupOwed); }
      else {
        CHECK(s.busyObserved && s.pgaValid && s.fagcValid && s.pgaWord==0xABC6 && s.fagcWord==0xDACB);
        CHECK(s.commandAccepted && s.commandTimeValid && s.statusWord==0x0AB9 && b.writeCount==startWrites+1);
        CHECK(s.fresh==(scenario==3) && status.ok()==s.fresh && s.fresh==!r.cleanupOwed);
        CHECK(s.statusTimeValid && s.statusAtUs>s.commandAtUs);
        if (s.fresh) { CHECK(d.settingsSnapshot().trust==ConfigurationTrust::VERIFIED); }
        if (scenario==7) { CHECK(s.linkLossObserved && b.words[16]==1); }
      }
    }
  }
  // SNLS505H table 8-2. A failed read can consume a latched link loss
  // without delivering the bit. A failure before the read preserves history.
  for (unsigned sample = 0; sample < 4; ++sample) {
    Controller bus; Driver device;
    if (!p22Ready(device, bus, Variant::DP83822I, 0)) { return; }
    OperationToken token;
    bus.words[16] = 1;
    CHECK(device.startDp83822Alcd(true, allowance(), token).inProgress());
    bool baseline = false;
    for (unsigned i = 0; i < 40 && !baseline; ++i) {
      const auto first = bus.frames;
      CHECK(pollOne(device, bus, token).inProgress());
      baseline = bus.frames == first + 2 && bus.trace[first].target == 1 && bus.trace[first+1].target == 1;
    }
    CHECK(baseline && !device.dp83822CableSnapshot().commandPossible);
    const bool physts = sample == 3;
    const bool delivered = sample == 0 || physts;
    const bool effectFree = sample == 2;
    bus.lowLatch = !effectFree && !physts;
    if (physts) { bus.words[16] = 0; }
    if (!delivered) { bus.failFrame = static_cast<int>(bus.frames); bus.failAfterEffect = !effectFree; }
    EvidenceSnapshot evidence;
    const auto source = physts ? EvidenceSource::PHYSTS : EvidenceSource::BMSR;
    const auto read = device.acquireEvidence(evidenceBit(source), evidence, allowance().io);
    CHECK(delivered ? read.ok() : read.is(Err::MDIO_TIMEOUT));
    bus.words[16] = 1;
    const auto writes = bus.writeCount;
    const auto status = drain(device, bus, token);
    const auto result = take(device, token);
    const auto capture = device.dp83822CableSnapshot();
    CHECK(effectFree ? status.ok() : status.is(Err::RESULT_NOT_AVAILABLE));
    CHECK(capture.linkLossObserved == delivered && capture.linkHistoryLost == (sample == 1));
    CHECK(capture.commandPossible == effectFree && capture.fresh == effectFree);
    CHECK(bus.writeCount == writes + (effectFree ? 1U : 0U) && !result.cleanupOwed);
  }
  for (bool consumed : {false, true}) {
    Controller bus; Driver device;
    if (!p22Ready(device,bus,Variant::DP83822IF,0)) { return; }
    OperationToken token;
    bus.words[16] = 1;
    CHECK(device.startDp83822Alcd(true,allowance(),token).inProgress());
    for (unsigned i=0; i<40 && !device.dp83822CableSnapshot().commandAccepted; ++i) {
      CHECK(pollOne(device,bus,token).inProgress());
    }
    CHECK(device.dp83822CableSnapshot().commandAccepted);
    bus.lowLatch = consumed;
    bus.failFrame = static_cast<int>(bus.frames);
    bus.failAfterEffect = consumed;
    EvidenceSnapshot evidence;
    CHECK(device.acquireEvidence(evidenceBit(EvidenceSource::BMSR),evidence,allowance().io).is(Err::MDIO_TIMEOUT));
    CHECK(!bus.lowLatch);
    const auto status = drain(device,bus,token);
    const auto result = take(device,token);
    const auto capture = device.dp83822CableSnapshot();
    CHECK(consumed ? status.is(Err::RESULT_NOT_AVAILABLE) : status.ok());
    CHECK(capture.fresh == !consumed && !capture.linkLossObserved);
    CHECK(capture.linkHistoryLost == consumed);
    CHECK(capture.pgaValid && capture.fagcValid && result.cleanupOwed == consumed);
  }
  for (bool ownEee : {false, true}) {
    Controller bus;
    Driver device;
    if (!p22Ready(device, bus, Variant::DP83822I, 0)) { return; }
    OperationToken token;
    if (ownEee) {
      EeeSettings eee;
      eee.maintenanceAdmitted = true;
      CHECK(device.startConfigureEee(eee, allowance(), token).inProgress());
      CHECK(drain(device, bus, token).ok());
      take(device, token);
    }
    InterruptSettings irq;
    irq.maintenanceAdmitted = irq.pinAvailable = true;
    irq.misr1Mask = 1;
    CHECK(device.startConfigureInterrupts(irq, allowance(), token).inProgress());
    CHECK(drain(device, bus, token).ok());
    take(device, token);
    bus.words[16] = 1;
    CHECK(device.startDp83822Alcd(true, allowance(), token).inProgress());
    for (unsigned i = 0; i < 40 && !device.dp83822CableSnapshot().commandAccepted; ++i) {
      CHECK(pollOne(device, bus, token).inProgress());
    }
    CHECK(device.dp83822CableSnapshot().commandAccepted);
    EvidenceSnapshot evidence;
    CHECK(device.acquireEvidence(evidenceBit(EvidenceSource::MISR1), evidence, allowance().io).ok());
    CHECK(device.interruptSnapshot().trust == ConfigurationTrust::DIRTY);
    const auto primary = drain(device, bus, token);
    CHECK(primary.is(Err::INVALID_CONFIG) && primary.detail == static_cast<int32_t>(ConfigDetail::DEVICE_INVALIDATED));
    const auto result = take(device, token);
    const auto capture = device.dp83822CableSnapshot();
    CHECK(!capture.fresh && capture.pgaValid && capture.fagcValid);
    CHECK(!result.persistentRestored && result.cleanupOwed && result.temporaryMayBeActive && !result.cable.complete);
    const auto stop = device.stopCableTest(allowance(), token);
    CHECK(stop.inProgress());
    if (stop.inProgress()) {
      CHECK(drain(device, bus, token).ok());
      const auto restored = take(device, token);
      CHECK(restored.persistentRestored && !restored.cleanupOwed && bus.hardResets == 1);
      CHECK(device.interruptSnapshot().trust == ConfigurationTrust::VERIFIED);
    }
  }
  for (bool alcd : {false,true}) {
    Controller bus; Driver phy; if (!p22Ready(phy,bus,Variant::DP83822I,0)) { return; }
    bus.words[22]=0; bus.words[16]=alcd ? 1 : 0;
    const auto writes=bus.writeCount;
    OperationToken token;
    CHECK((alcd ? phy.startDp83822Alcd(true,allowance(),token) :
        phy.startDp83822Tdr(tdrOptions(),allowance(),token)).inProgress());
    CHECK(drain(phy,bus,token).is(Err::INVALID_CONFIG));
    CHECK(!take(phy,token).cleanupOwed && bus.writeCount==writes);
  }
  p22TransferFailures(false,false); p22TransferFailures(false,true); p22TransferFailures(true,false);
  Controller b; Driver d; if (!p22Ready(d,b,Variant::DP83822I,1)) { return; }
  OperationToken t{999}; const auto calls=b.calls,clocks=b.clocks;
  auto opts=tdrOptions(); opts.averaging=7;
  CHECK(d.startDp83822Tdr(opts,allowance(),t).is(Err::INVALID_PARAM));
  opts.averaging=3; opts.bypassRd=opts.bypassTd=true;
  CHECK(d.startDp83822Tdr(opts,allowance(),t).is(Err::INVALID_PARAM));
  opts.bypassTd=false; opts.peerQuiet=false;
  CHECK(!d.startDp83822Tdr(opts,allowance(),t).ok());
  CHECK(!d.startDp83822Alcd(false,allowance(),t).ok());
  CHECK(!d.startDp83822Alcd(true,allowance(0),t).ok());
  CHECK(b.calls==calls && b.clocks==clocks && t.value==999);
  for (bool alcd : {false,true}) {
    for (unsigned fault=0;fault<5;++fault) {
      Controller bus; Driver device; if (!p22Ready(device,bus,Variant::DP83822H,0)) { return; }
      bus.words[16]=alcd?1:0;
      if (alcd) { CHECK(device.startDp83822Alcd(true,allowance(),t).inProgress()); }
      else { CHECK(device.startDp83822Tdr(tdrOptions(),allowance(),t).inProgress()); }
      for (unsigned i=0;i<40 && !device.dp83822CableSnapshot().commandAccepted;++i) { CHECK(pollOne(device,bus,t).inProgress()); }
      CHECK(device.dp83822CableSnapshot().commandAccepted);
      if (fault==0) { CHECK(device.cancel(t).ok()); }
      if (fault==1) { bus.releaseCall=static_cast<int>(bus.calls); }
      if (fault==2) { bus.now=allowance().io.deadlineUs; }
      if (fault==3) { bus.regressCall=static_cast<int>(bus.calls); }
      if (fault==4) { CHECK(device.invalidateDeviceState(InvalidationReason::EXTERNAL_RESET).ok()); }
      if (device.operationSnapshot().state==OperationState::RUNNING) { CHECK(!drain(device,bus,t).ok()); }
      const auto primary=take(device,t);
      CHECK(!primary.status.ok() && !device.dp83822CableSnapshot().fresh);
      CHECK(primary.cleanupOwed==(fault!=4));
    }
  }
  {
    Controller ref; Driver base; if (!p22Ready(base,ref,Variant::DP83822H,0)) { return; }
    opts=tdrOptions();
    CHECK(base.startDp83822Tdr(opts,allowance(),t).inProgress() && drain(base,ref,t).ok()); take(base,t);
    const auto origin=ref.frames;
    CHECK(base.stopCableTest(allowance(),t).inProgress() && drain(base,ref,t).ok()); take(base,t);
    for (unsigned i=0;i<ref.frames-origin;++i) {
      Controller bus; Driver device; if (!p22Ready(device,bus,Variant::DP83822H,0)) { return; }
      CHECK(device.startDp83822Tdr(opts,allowance(),t).inProgress() && drain(device,bus,t).ok());
      const auto primary=take(device,t); CHECK(primary.status.ok() && primary.cleanupOwed);
      CHECK(device.stopCableTest(allowance(),t).inProgress()); bus.failFrame=static_cast<int>(bus.frames+i);
      CHECK(!drain(device,bus,t).ok()); const auto stopResult=take(device,t);
      CHECK(stopResult.status.is(Err::MDIO_TIMEOUT) && stopResult.cleanupOwed && !stopResult.persistentRestored);
      CHECK(device.stopCableTest(allowance(),t).inProgress());
      const auto retry=drain(device,bus,t);
      if (!retry.ok()) { std::fprintf(stderr,"Cable restore retry after frame %u: %s\n",i,retry.msg); }
      CHECK(retry.ok() && take(device,t).persistentRestored);
    }
  }
  for (unsigned average=0;average<=6;++average) {
    for (unsigned selection=0;selection<6;++selection) {
      opts=tdrOptions(); opts.averaging=static_cast<uint8_t>(average);
      opts.crossDisable=(selection&1U)!=0; opts.bypassTd=selection/2==1; opts.bypassRd=selection/2==2;
      CHECK(d.startDp83822Tdr(opts,allowance(),t).inProgress() && drain(d,b,t).ok()); take(d,t);
      const uint16_t pairBits[]={0,0x4000,0x2000,0x6000,0x1000,0x5000};
      CHECK((b.ext[0x170]&0x7700U)==(pairBits[selection]|(average<<8U)));
      Dp83822Peak p; const auto capture=d.dp83822CableSnapshot();
      CHECK(decodeDp83822Peak(capture,true,1,p).ok()!=opts.bypassRd);
      CHECK(decodeDp83822Peak(capture,false,1,p).ok()!=opts.bypassTd);
      CHECK(d.stopCableTest(allowance(),t).inProgress() && drain(d,b,t).ok()); take(d,t);
      b.frames=b.calls=b.writeCount=0; // Fresh bounded trace storage for the next independent vector.
    }
  }
}

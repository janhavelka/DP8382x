// Literal SNLS505H tables 7-3, 8-10/11/17/23/36/78.
void p22MiiPhase() {
  p22Interface=MacInterface::MII;
  auto s=clockProfile(p22Interface);
  s.miiPhaseOwned=true;
  const uint16_t commands[]={0x10,0x11,0x12,0x13,0x14,0x15,0x16,0x17,
                             0x18,0x19,0x1A,0x1B,0x1C,0x1D,0x1E,0x1F};
  for (uint8_t code=0; code<16; ++code) {
    Controller b; Driver d; ready(d,b);
    b.ext[0x42]=static_cast<uint16_t>(0xA010U | (15-code)); // RO and W1S read values must never leak into writes.
    s.miiPhaseCode=code;
    InterfaceResult r;
    const auto first=b.frames, calls=b.calls;
    CHECK(d.configureInterface(s,r,{1000000,13}).is(Err::OPERATION_TIMEOUT));
    CHECK(b.frames==first && !d.interfaceSnapshot().desiredValid);
    CHECK(d.configureInterface(s,r,{1000000,14}).ok());
    CHECK(b.frames==first+14 && b.calls==calls+5);
    CHECK(b.trace[first].reg==23 && b.trace[first+1].reg==23);
    for (unsigned i : {2U,6U,10U}) {
      CHECK(b.trace[first+i].reg==13 && b.trace[first+i].value==31);
      CHECK(b.trace[first+i+1].reg==14 && b.trace[first+i+1].value==0x42);
      CHECK(b.trace[first+i+2].reg==13 && b.trace[first+i+2].value==0x401F);
      CHECK(b.trace[first+i+3].reg==14 && b.trace[first+i+3].target==0x42);
      CHECK(b.trace[first+i+3].kind==(i==6 ? FrameKind::WRITE : FrameKind::READ));
    }
    CHECK(b.trace[first+9].value==commands[code]);
    CHECK(r.interfaceState.miiPhaseAction==PhaseAction::ACCEPTED && r.interfaceState.acceptedPhaseCode==code);
    CHECK(r.interfaceState.raw[9]==code && (r.interfaceState.validMask & 0x200));
    const auto writes=b.mutations;
    OperationToken token;
    CHECK(d.startVerify(budget(),token).inProgress() && drain(d,b,token).ok());
    CHECK(take(d,token).persistentRestored && b.mutations==writes);
    CHECK(d.configureInterface(s,r,{1000000,14}).ok() && !r.mutationAttempted && b.mutations==writes);
    CHECK(d.startInitialize({ResetKind::HARD},budget(),token).inProgress() && drain(d,b,token).ok());
    CHECK(take(d,token).persistentRestored && b.ext[0x42]==code && b.mutations==writes+2);
  }
  s.miiPhaseCode=9;
  for (unsigned cut=0;cut<14;++cut) for (const bool effected : {false,true}) {
    Controller b; Driver d; ready(d,b); b.ext[0x42]=2;
    const auto first=b.frames;
    b.failFrame=static_cast<int>(first+cut); b.acceptedFailure=effected;
    InterfaceResult r;
    CHECK(d.configureInterface(s,r,{1000000,14}).is(Err::MDIO_TIMEOUT));
    const bool possible=cut>9 || (cut==9 && effected);
    CHECK(r.mutationPossible==possible && !r.verified && d.operationSnapshot().cleanupOwed==possible);
    CHECK(r.completedFrames==cut && r.attemptedFrames==cut+1 && !b.locked && b.calls==b.releases);
    CHECK(r.interfaceState.miiPhaseAction==(cut>9 ? PhaseAction::ACCEPTED :
                                          possible ? PhaseAction::UNCERTAIN : PhaseAction::NONE));
    CHECK(b.ext[0x42]==(possible ? 9 : 2));
    if (cut==9 && effected) {
      OperationToken t;
      const auto writes=b.mutations;
      t.value=771;
      const auto held=b.calls;
      CHECK(d.startInitialize({ResetKind::NONE},budget(),t).is(Err::BUSY));
      CHECK(t.value==771 && b.calls==held && b.mutations==writes);
      CHECK(d.startInitialize({ResetKind::HARD},budget(),t).inProgress() && drain(d,b,t).ok());
      CHECK(take(d,t).persistentRestored && b.ext[0x42]==9 && b.mutations==writes+2);
    }
  }
  {
    Controller damaged; Driver driver; ready(driver,damaged);
    damaged.corruptFrame=static_cast<int>(damaged.frames+13);
    InterfaceResult mismatch;
    CHECK(driver.configureInterface(s,mismatch,{1000000,14}).is(Err::CONFIG_MISMATCH));
    CHECK(mismatch.mismatch.valid && mismatch.mismatch.mask==15 && mismatch.mismatch.observed==8);
    CHECK(mismatch.interfaceState.miiPhaseAction==PhaseAction::ACCEPTED && driver.operationSnapshot().cleanupOwed);
    const auto writes=damaged.mutations;
    OperationToken t;
    CHECK(driver.startInitialize({ResetKind::NONE},budget(),t).inProgress() && drain(driver,damaged,t).ok());
    CHECK(take(driver,t).persistentRestored && damaged.mutations==writes);
  }
  Controller b; Driver d; ready(d,b);
  InterfaceResult r;
  const auto calls=b.calls, clocks=b.clocks;
  s.miiPhaseCode=16;
  CHECK(d.configureInterface(s,r,{1000000,14}).is(Err::INVALID_PARAM) && b.calls==calls && b.clocks==clocks);
  s.miiPhaseCode=9; b.words[23]=0x026D;
  CHECK(d.configureInterface(s,r,{1000000,14}).is(Err::CONFIG_MISMATCH) && !r.mutationAttempted);
  CHECK(d.evidenceSnapshot().samples[static_cast<unsigned>(EvidenceSource::RCSR)].eventBits==12);
  b.words[23]=0x0041; b.releaseCall=static_cast<int>(b.calls+3);
  CHECK(d.configureInterface(s,r,{1000000,14}).is(Err::MDIO_ERROR));
  CHECK(r.mutationCompleted && r.interfaceState.miiPhaseAction==PhaseAction::ACCEPTED && !r.verified && r.primary.ok() && !r.release.ok());
}

void p22Compatibility() {
  for (const auto mode : {MacInterface::MII,MacInterface::RMII,MacInterface::RGMII}) {
    p22Interface=mode;
    Controller b; Driver d; initializeClockBoard(d,b);
    auto s=clockProfile(mode);
    s.dp83822CompatibilityOwned=true;
    s.oddNibbleDisable=s.fastRxDv=s.idleRxError=true;
    s.collisionFullDuplex=s.isolateMiiWhenLinked=s.shortIpg=mode==MacInterface::MII;
    s.enhancedRmii=s.rmiiRxClk=s.bypassRecoveredFifo=mode==MacInterface::RMII;
    s.rgmiiSyncOwned=s.rgmiiTxSynced=s.sharedClockReference=mode==MacInterface::RGMII;
    s.isolationOwned=s.isolate=true;
    b.words[9]=0x0120; b.words[10]=0x0040; b.words[16]=1; b.words[17]=2; b.ext[0x456]=0xA008;
    InterfaceResult r;
    CHECK(d.configureInterface(s,r,{1000000,60}).ok());
    CHECK(r.verified && b.words[9]==(mode==MacInterface::RMII ? 0x0322 : 0x0122));
    CHECK(b.words[10]==(mode==MacInterface::MII ? 0x004E : mode==MacInterface::RMII ? 0x0047 : 0x0046));
    CHECK(b.words[17]==(mode==MacInterface::MII ? 0x12 : 2));
    CHECK(b.ext[0x456]==(mode==MacInterface::MII ? 0xA008 : 0xA000) && (b.words[0]&0x0400));
    if (mode==MacInterface::RGMII) CHECK(b.words[23]==0x0E41);
    if (mode==MacInterface::RMII) CHECK(b.words[23]==0x0020);
    s=clockProfile(mode); s.dp83822CompatibilityOwned=true; s.isolationOwned=true;
    s.rgmiiSyncOwned=mode==MacInterface::RGMII;
    CHECK(d.configureInterface(s,r,{1000000,60}).ok());
    CHECK(b.words[9]==0x0120 && b.words[10]==0x0040 && b.words[17]==2 && b.ext[0x456]==0xA000);
    CHECK(!(b.words[0]&0x0400));
  }
  p22Interface=MacInterface::RMII;
  for (bool follower : {false,true}) {
    Controller b; Driver d; initializeClockBoard(d,b,0,0,follower);
    auto s=clockProfile(p22Interface);
    s.rmiiClock=follower ? RmiiClock::FOLLOWER_50MHZ : RmiiClock::LEADER_25MHZ;
    s.referenceClockMHz=follower ? 50 : 25;
    s.revision10=true; s.txClockShift=true;
    const uint32_t bounds[]={16800,2400,7200,12000};
    for (uint8_t code=0;code<4;++code) for (const auto ppm : {uint16_t{50},uint16_t{100}}) {
      s.elasticityCode=code; s.clockTolerancePpm=ppm;
      s.maxFrameBytes=bounds[code]/(ppm==50 ? 1U : 2U);
      InterfaceResult r;
      CHECK(d.configureInterface(s,r,{1000000,7}).ok());
      CHECK(b.words[23]==((follower ? 0x01F0 : 0x0170) | code));
      const auto calls=b.calls, clocks=b.clocks;
      ++s.maxFrameBytes;
      CHECK(d.configureInterface(s,r,{1000000,7}).is(Err::INVALID_CONFIG) && b.calls==calls && b.clocks==clocks);
    }
  }
}

void p22CompatibilityFaults() {
  p22Interface=MacInterface::MII;
  auto s=clockProfile(p22Interface);
  s.dp83822CompatibilityOwned=s.isolationOwned=s.isolate=true;
  s.fastRxDv=s.oddNibbleDisable=s.collisionFullDuplex=s.shortIpg=true;
  // Three preflight samples, GPIO2 mux read, three C22 RMW/readbacks, vendor GENCFG RMW/readback,
  // MII mode confirmation, and the final BMCR RMW/readback.
  constexpr unsigned cost=29;
  for (unsigned cut=0;cut<cost;++cut) for (bool accepted : {false,true}) {
    Controller b; Driver d; ready(d,b);
    b.failFrame=static_cast<int>(b.frames+cut); b.acceptedFailure=accepted;
    InterfaceResult r;
    CHECK(d.configureInterface(s,r,{1000000,cost}).is(Err::MDIO_TIMEOUT));
    CHECK(r.attemptedFrames==cut+1 && r.completedFrames==cut && !r.verified && b.calls==b.releases);
    const bool effect=cut>8 || (cut==8 && accepted);
    CHECK(r.mutationPossible==effect && d.operationSnapshot().cleanupOwed==effect);
  }
  for (unsigned hold=0;hold<13;++hold) {
    Controller b; Driver d; ready(d,b);
    b.releaseCall=static_cast<int>(b.calls+hold);
    InterfaceResult r;
    CHECK(d.configureInterface(s,r,{1000000,cost}).is(Err::MDIO_ERROR));
    CHECK(r.primary.ok() && !r.release.ok() && !r.verified && r.mutationPossible==(hold>1));
  }
}
void p22PhaseAndCompatibility() {
  for (unsigned nibble=0;nibble<17;++nibble) for (bool rxDv : {true,false}) {
    bool up=false, full=false;
    unsigned speed=77;
    const bool valid=decodeDp83822InBand(rxDv,static_cast<uint8_t>(nibble),up,speed,full);
    const bool expected=!rxDv && (nibble<=3 || (nibble>=8 && nibble<=11));
    CHECK(valid==expected);
    if (expected) {
      CHECK(up==(nibble%2==1) && full==(nibble>=8));
      CHECK(speed==((nibble%8)<2 ? 10U : 100U));
    } else { CHECK(!up && !full && speed==77); }
  }
  for (auto grade : {Variant::DP83822I,Variant::DP83822H,Variant::DP83822IF,Variant::DP83822HF}) {
    test::declaredVariant=grade;
    p22MiiPhase();
    p22Compatibility();
    p22CompatibilityFaults();
  }
}

// SNLS505H tables 8-87..131 and SNLA261A tables 2-4 and 2-10. This
// controller owns a W1S level indication and a destructive RXFS event byte.
void p22Wake() {
  for (const auto part:{Variant::DP83822I,Variant::DP83822H,Variant::DP83822IF,Variant::DP83822HF}) {
    test::declaredVariant=part;
    for (const auto medium:{Medium::COPPER,Medium::FIBER}) {
      if (medium==Medium::FIBER && (part==Variant::DP83822I || part==Variant::DP83822H)) continue;
      for (const auto iface:{MacInterface::MII,MacInterface::RMII,MacInterface::RGMII}) {
        if (medium==Medium::FIBER && iface==MacInterface::RGMII) continue;
        Controller bus; Driver driver;
        bus.medium=medium; bus.boardInterface=iface; bus.defaults(); ready(driver,bus);
        Dp83822WakeSettings policy;
        policy.wake=settings();
        const uint8_t mac[]={0x00,0x17,0x83,0xF3,0xA1,0x38};
        const uint8_t password[]={0x3C,0x41,0x9D,0x44,0xBB,0x5E};
        for (unsigned i=0;i<6;++i) { policy.wake.mac[i]=mac[i]; policy.wake.password[i]=password[i]; }
        policy.filter.patternMatch=true;
        for (unsigned i=0;i<8;++i) policy.filter.pattern[i]=static_cast<uint8_t>(1U+0x22U*i);
        policy.filter.pattern[62]=0x13; policy.filter.pattern[63]=0xAC;
        policy.filter.ignoreMask[0]=0xFF00; policy.filter.ignoreMask[1]=0xFFFF;
        policy.filter.ignoreMask[2]=0xFFFF; policy.filter.ignoreMask[3]=0x7FFF;
        policy.filter.patternOffset=63; policy.filter.alternateSfd=true;
        policy.filter.bitNibbleSwap=3; policy.wake.pulseWidth=2;
        OperationToken token;
        const auto initialCalls=bus.calls, initialClocks=bus.clocks;
        for (unsigned invalid:{0U,1U,2U}) {
          auto bad=policy;
          if (invalid==0) bad.filter.patternOffset=64;
          if (invalid==1) bad.filter.bitNibbleSwap=4;
          if (invalid==2) bad.filter.magicMatch=false;
          CHECK(!driver.startConfigureDp83822Wake(bad,budget(),token).inProgress());
        }
        CHECK(bus.calls==initialCalls && bus.clocks==initialClocks && !driver.wakeSnapshot().desiredValid);
        bus.ext[0x4A0]=0x10C2; // Pattern already armed with unknown bit 6 set.
        bus.ext[0x4A1]=0x00E3; bus.words[19]=0x0202;
        auto first=bus.frames;
        CHECK(driver.startConfigureDp83822Wake(policy,budget(),token).inProgress());
        CHECK(drain(driver,bus,token).ok());
        Dp83822WakeSnapshot matched; OperationResult result;
        CHECK(driver.takeResult(token,result,matched).ok());
        CHECK(result.status.ok() && result.persistentRestored && !bus.matchWhileEnabled && bus.pendingWake);
        CHECK(bus.ext[0x4A0]==0xF5E3 && bus.ext[0x4A1]==0x1000 && bus.ext[0x4CC]==63);
        const uint16_t literal[]={0x1700,0xF383,0x38A1,0x413C,0x449D,0x5EBB,0x2301,0x6745,0xAB89,0xEFCD};
        for (unsigned i=0;i<10;++i) CHECK(bus.ext[0x4A2+i]==literal[i]);
        CHECK(bus.ext[0x4C7]==0xAC13 && matched.rawPattern[31]==0xAC13 && matched.patternValidMask==UINT32_MAX);
        CHECK(matched.ignoreValidMask==15 && matched.offsetValid && matched.rawOffset==63);
        CHECK(bus.ext[0x4C8]==0xFF00 && bus.ext[0x4C9]==0xFFFF && bus.ext[0x4CA]==0xFFFF && bus.ext[0x4CB]==0x7FFF);
        CHECK(sample(driver.evidenceSnapshot(),EvidenceSource::RXFS).eventBits==0xE3);
        harvestBeforeWrites(bus,first);
        for (unsigned i=first;i<bus.frames;++i) {
          const auto& w=bus.trace[i];
          if (semantic(w) && w.target==0x4A0) CHECK((w.value&0x0840)==0x0040);
        }
        first=bus.frames;
        CHECK(driver.acknowledgeWake(budget(),token).inProgress() && drain(driver,bus,token).ok());
        take(driver,token);
        CHECK(!bus.pendingWake && bus.ext[0x4A0]==0xF5E3 && writes(bus,first,0x4A0)==1);
        for (unsigned i=first;i<bus.frames;++i) if (semantic(bus.trace[i]) && bus.trace[i].target==0x4A0) CHECK(bus.trace[i].value==0xFDE3);
        // An identical request reads the match bank without a target write.
        const auto mutations=bus.mutations;
        CHECK(driver.startConfigureDp83822Wake(policy,budget(),token).inProgress() && drain(driver,bus,token).ok());
        take(driver,token); CHECK(bus.mutations==mutations);
        WakeSnapshot read; read.rawControl=0x5A5A;
        first=bus.frames;
        CHECK(driver.readWakeStatus(read,{1000000,180}).is(Err::OPERATION_TIMEOUT));
        CHECK(bus.frames==first && read.rawControl==0x5A5A);
        CHECK(driver.readWakeStatus(read,{1000000,181}).ok() && bus.frames==first+181);
        const auto cachedCalls=bus.calls;
        CHECK(driver.dp83822WakeSnapshot().rawPattern[0]==0x2301 && driver.wakeSnapshot().trust==ConfigurationTrust::VERIFIED);
        CHECK(bus.calls==cachedCalls);

        for (unsigned code=0;code<=3;++code) {
          policy.wake.secureOn=false; policy.wake.levelMode=false; policy.wake.crcGate=false;
          policy.filter.magicMatch=false; policy.filter.alternateSfd=false;
          policy.filter.patternOffset=code==0?0:12;
          policy.wake.pulseWidth=policy.filter.bitNibbleSwap=static_cast<uint8_t>(code);
          CHECK(driver.startConfigureDp83822Wake(policy,budget(),token).inProgress() && drain(driver,bus,token).ok());
          take(driver,token);
          CHECK(bus.ext[0x4A0]==(0x00C2U|(code<<14U)|(code<<9U)));
        }
        for (const auto pin:{WakeRoute::LED0,WakeRoute::LED1,WakeRoute::LED2,WakeRoute::LED3}) {
          policy.wake.route=pin; policy.wake.pinAvailable=policy.wake.colUnused=policy.wake.led1ClockUnused=true;
          const auto before=bus.calls;
          const auto status=driver.startConfigureDp83822Wake(policy,budget(),token);
          if (pin==WakeRoute::LED0 || (pin==WakeRoute::LED1 && medium==Medium::FIBER) ||
              (pin==WakeRoute::LED3 && iface!=MacInterface::RMII)) {
            CHECK(!status.inProgress() && bus.calls==before); continue;
          }
          const auto finish=status.inProgress()?drain(driver,bus,token):status;
          CHECK(finish.ok());
          if (!finish.ok()) std::fprintf(stderr,"grade %u medium %u interface %u pin %u: %s (%d)\n",
              unsigned(part),unsigned(medium),unsigned(iface),unsigned(pin),finish.msg,int(finish.code));
          take(driver,token);
          if (pin==WakeRoute::LED2) CHECK((bus.ext[0x463]&7U)==2U);
          if (pin==WakeRoute::LED1) CHECK((bus.ext[0x462]&7U)==2U);
          if (pin==WakeRoute::LED3) CHECK((bus.ext[0x462]&0x0700U)==0x0200U);
        }
      }
    }
  }
  {
    Controller bus; Driver driver; ready(driver,bus);
    auto magic=settings(); magic.secureOn=false; magic.crcGate=false;
    InterruptSettings irq;
    irq.sharedSource=InterruptSharedSource::WAKE;
    irq.globalEnable=irq.outputEnable=irq.maintenanceAdmitted=irq.pinAvailable=true;
    irq.misr2Mask=2;
    OperationToken token;
    CHECK(driver.startConfigureInterrupts(irq,budget(),token).inProgress());
    CHECK(drain(driver,bus,token).ok()); take(driver,token);
    magic.pinAvailable=true; magic.route=WakeRoute::INTERRUPT;
    configured(driver,bus,magic);
    CHECK(bus.ext[0x4A0]==0x0181 && bus.words[19]==2);
    // ACK must also cover reinstalling the DP83822 interrupt masks after
    // the consuming reads. One frame short must prevent even the ID read.
    const auto first=bus.frames;
    CHECK(driver.acknowledgeWake(budget(25+27),token).inProgress() && drain(driver,bus,token).ok()); take(driver,token);
    for (unsigned i=first;i<bus.frames;++i) {
      if (semantic(bus.trace[i]) && bus.trace[i].target==0x4A0) CHECK(bus.trace[i].value==0x0981);
    }
    CHECK(writes(bus,first,0x4A0)==1 && bus.words[19]==2 && driver.interruptSnapshot().trust==ConfigurationTrust::VERIFIED);
    const auto before=bus.calls;
    CHECK(driver.acknowledgeWake(budget(25+26),token).inProgress());
    const auto denied=poll(driver,bus,token);
    CHECK(denied.is(Err::OPERATION_TIMEOUT) && denied.detail==static_cast<int32_t>(TimeoutDetail::FRAME_BUDGET));
    CHECK(bus.calls==before);
    CHECK(!take(driver,token).mutationAttempted);
  }
  // Fail each frame in an entire rekey, including every selector, target
  // write and readback. The fake applies an ambiguous target before timeout.
  unsigned rekeyFrames=0;
  for (int cut=-1;cut<static_cast<int>(rekeyFrames);++cut) {
    Controller bus; Driver driver; ready(driver,bus);
    bus.ext[0x4A0]=0x0181;
    const auto begin=bus.frames,mutations=bus.mutations;
    Dp83822WakeSettings policy; policy.wake=settings(); policy.filter.patternMatch=true;
    policy.filter.pattern[63]=0xB7; policy.filter.ignoreMask[3]=0x4000;
    if (cut>=0) bus.failFrame=int(begin)+cut;
    OperationToken token;
    CHECK(driver.startConfigureDp83822Wake(policy,budget(),token).inProgress());
    const auto status=drain(driver,bus,token);
    const auto result=take(driver,token);
    if (cut==-1) {
      CHECK(status.ok()); rekeyFrames=bus.frames-begin;
      CHECK(rekeyFrames==555 && result.persistentRestored);
      // Disrupt every domain, then replay desired words and verify them.
      CHECK(driver.startInitialize({ResetKind::HARD},budget(),token).inProgress());
      CHECK(drain(driver,bus,token).ok()); take(driver,token);
      CHECK(bus.ext[0x4C7]==0xB700 && bus.ext[0x4CB]==0x4000 && bus.ext[0x4A0]==0x11A3);
    } else {
      CHECK(status.is(Err::MDIO_TIMEOUT) && bus.frames==begin+unsigned(cut)+1 && !result.persistentRestored);
      CHECK(!bus.matchWhileEnabled);
      if (bus.mutations!=mutations) CHECK(result.mutationPossible && result.cleanupOwed);
    }
  }
  // Every failed frame of a 181-frame live pass leaves the caller's output
  // unchanged. The RXFS read immediately before MISR2 still survives.
  for (int cut=0;cut<181;++cut) {
    Controller bus; Driver driver; ready(driver,bus); bus.ext[0x4A1]=0xE3;
    bus.failFrame=static_cast<int>(bus.frames)+cut;
    WakeSnapshot output; output.rawControl=0xCAFE;
    CHECK(driver.readWakeStatus(output,{1000000,181}).is(Err::MDIO_TIMEOUT) && output.rawControl==0xCAFE);
    if (cut==180) CHECK(sample(driver.evidenceSnapshot(),EvidenceSource::RXFS).eventBits==0xE3);
  }
  for (const bool afterMutation:{false,true}) {
    Controller bus; Driver driver; ready(driver,bus);
    Dp83822WakeSettings policy; policy.wake=settings(); policy.filter.patternMatch=true;
    policy.filter.pattern[63]=0x9E;
    OperationToken token;
    CHECK(driver.startConfigureDp83822Wake(policy,budget(),token).inProgress());
    const auto mutations=bus.mutations;
    if (afterMutation) {
      for (unsigned i=0;i<60 && bus.mutations==mutations;++i) CHECK(poll(driver,bus,token).inProgress());
      CHECK(bus.mutations>mutations);
    }
    const auto frames=bus.frames, clocks=bus.clocks;
    CHECK(driver.cancel(token).ok() && bus.frames==frames && bus.clocks==clocks);
    const auto result=take(driver,token);
    CHECK(!result.status.ok() && result.cleanupOwed==afterMutation);
  }
  {
    Controller bus; Driver driver; ready(driver,bus);
    Dp83822WakeSettings policy; policy.wake=settings(); policy.filter.pattern[63]=0x9E;
    OperationToken token;
    bus.ext[0x4A0]=0x0181;
    const auto mutations=bus.mutations;
    CHECK(driver.startConfigureDp83822Wake(policy,budget(554),token).inProgress());
    CHECK(drain(driver,bus,token).is(Err::OPERATION_TIMEOUT));
    CHECK(!take(driver,token).mutationPossible && bus.mutations==mutations);
    CHECK(driver.startConfigureDp83822Wake(policy,budget(555),token).inProgress());
    CHECK(drain(driver,bus,token).ok());
    bus.ext[0x4C7]=0xDEAD; bus.ext[0x4A1]=0x1002;
    WakeSnapshot output; output.rawControl=0x5A5A;
    bus.releaseCall=static_cast<int>(bus.calls)+44;
    CHECK(!driver.readWakeStatus(output,{1000000,181}).ok() && output.rawControl==0x5A5A);
    CHECK(driver.dp83822WakeSnapshot().rawPattern[31]==0xDEAD);
    CHECK((sample(driver.evidenceSnapshot(),EvidenceSource::RXFS).eventBits&2U)!=0U);
    OperationResult result; Dp83822WakeSnapshot frozen;
    CHECK(driver.takeResult(token,result,frozen).ok() && result.status.ok());
    CHECK(frozen.rawPattern[31]==0x9E00 && frozen.patternValidMask==UINT32_MAX);
  }
}

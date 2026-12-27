// SNLS505H tables 8-17/24/25/31/33/34/76/78/81/87. Use independent words.
void optional() {
  for (const auto grade : grades) {
    for (unsigned role=0; role<4; ++role) {
      Bus b; Driver d; ready(d,b,grade,role);
      PowerSettings power;
      power.managementClockAvailable=power.maintenanceAdmitted=power.clockLossApproved=true;
      power.passiveSleep=true;
      power.deepExit=DeepExitSelection::MS_50;
      b.vendor[0x428]=0x0030;
      OperationToken token;
      const auto count=b.calls;
      if (role==1) {
        CHECK(!d.startConfigurePower(power,budget(),token).inProgress());
        CHECK(b.calls==count);
        power.passiveSleep=false;
      }
      CHECK(d.startConfigurePower(power,budget(),token).inProgress());
      const auto powered=finish(d,b,token);
      CHECK(powered.status.ok());
      CHECK((b.words[17]&0xF000U)==(role==1?0U:0x7000U));
      CHECK(b.vendor[0x428]==0x0038);
      b.words[22]=0;
      b.indication=0x0400;
      PowerSnapshot observed{};
      CHECK(d.readPowerStatus(observed,budget().io).ok());
      CHECK(observed.deepValid && observed.rawDeep==0x0038 && (observed.rawBiscr&0x0400U));
      if (role!=1) { CHECK(observed.state==PowerState::PASSIVE_SLEEP_INDICATED); }
      CHECK(!b.indication);
      power.passiveSleep=false;
      power.deepExit=DeepExitSelection::MS_100;
      CHECK(d.startConfigurePower(power,budget(),token).inProgress());
      CHECK(finish(d,b,token).status.ok() && b.vendor[0x428]==0x0030);
      if (role!=1) {
        power.activeSleep=true;
        CHECK(d.startConfigurePower(power,budget(),token).inProgress());
        CHECK(finish(d,b,token).status.ok() && (b.words[17]&0xF000U)==0x6000);
        power.activeSleep=false;
        power.request=PowerRequest::IEEE_POWER_DOWN; power.disablePll=true;
        CHECK(d.startConfigurePower(power,budget(),token).inProgress());
        CHECK(finish(d,b,token).status.ok() && (b.words[0]&0x800U) && (b.words[17]&0x8000U));
        power.request=PowerRequest::NORMAL; power.disablePll=false;
        CHECK(d.startConfigurePower(power,budget(),token).inProgress());
        CHECK(finish(d,b,token).status.ok() && !(b.words[0]&0x800U) && !(b.words[17]&0x8000U));
      }
      power.request=PowerRequest::DEEP_POWER_DOWN;
      const auto before=b.calls;
      CHECK(!d.startConfigurePower(power,budget(),token).inProgress() && b.calls==before);

      PinSettings pins{};
      pins.maintenanceAdmitted=pins.macStopped=pins.outputsQuiesced=pins.colUnused=true;
      pins.availableMask=7; pins.led1ClockUnused=true;
      pins.pins[2].function=PinFunction::LED; pins.pins[2].source=LedSource::PRBS_ERROR;
      pins.pins[1]={PinFunction::LED,LedSource::LINK_LOST,LedPolarity::ACTIVE_HIGH,LedDrive::HIGH};
      PinResult pr{};
      CHECK(d.configurePins(pins,pr,budget().io).ok());
      CHECK(pr.verified && (b.vendor[0x25]&0x7B)==0x70 && (b.vendor[0x463]&7)==1);
      CHECK((b.vendor[0x460]&0x0F00)==0x0D00 && (b.vendor[0x469]&0x0700)==0x0700);
      pins.enhancedLinkOwned=pins.enhancedLink=pins.led0ActivityOwned=pins.led0Activity=true;
      for (unsigned source=0; source<=14; ++source) {
        pins.pins[2].source=static_cast<LedSource>(source);
        CHECK(d.configurePins(pins,pr,budget().io).ok());
        CHECK((b.vendor[0x25]&0x7B)==source*8 && (b.words[10]&0x10U) && !(b.words[25]&0x20U));
      }
      pins.pins[2].source=static_cast<LedSource>(15);
      const auto invalid=b.calls;
      CHECK(!d.configurePins(pins,pr,budget().io).ok() && b.calls==invalid);
      pins.pins[2].source=LedSource::LINK;
      pins.pins[0].function=PinFunction::LED;
      const auto calls=b.calls;
      CHECK(!d.configurePins(pins,pr,budget().io).ok() && b.calls==calls);
    }
    Bus b; Driver d; ready(d,b,grade);
    Dp83822SfdSettings cfg{Dp83822SfdPin::GPIO2,Dp83822SfdPin::LED0,2,6,false,true,true,true};
    OperationToken t;
    b.vendor[0x003F]=0x00F0;
    CHECK(d.startConfigureDp83822Sfd(cfg,budget(),t).inProgress());
    const auto r=finish(d,b,t);
    CHECK(r.status.ok() && r.persistentRestored && r.commandAccepted);
    CHECK(b.vendor[0x003F]==0x58F0 && b.vendor[0x003E]==0x0073 && b.vendor[0x0463]==4);
    CHECK(b.vendor[0x0456]==0x000A);
    auto a=std::find_if(b.trace.begin(),b.trace.end(),[](auto f){return effect(f,0x0463,4);});
    auto g=std::find_if(a,b.trace.end(),[](auto f){return effect(f,0x0456,10);});
    auto z=std::find_if(g,b.trace.end(),[](auto f){return effect(f,31,0x4000);});
    CHECK(z!=b.trace.end());
    cfg.accuracyAid=true;
    b.vendor[0x04A0]=0x1040; // Preserve CRC and the unnamed-policy bit 6.
    b.vendor[0x04A1]=0xE3;
    CHECK(d.startConfigureDp83822Sfd(cfg,budget(),t).inProgress());
    CHECK(finish(d,b,t).status.ok());
    CHECK(b.vendor[0x04A0]==0x10C0 && b.vendor[0x04A1]==0x1000);
    CHECK(d.dp83822SfdSnapshot().observedMask==0x7B);
    cfg.accuracyAid=false;
    CHECK(d.startConfigureDp83822Sfd(cfg,budget(),t).inProgress());
    CHECK(finish(d,b,t).status.ok() && b.vendor[0x04A0]==0x1040 && b.vendor[0x04A1]==0);
    OperationBudget empty=budget(); empty.io.maxFrames=0;
    CHECK(!d.startConfigureDp83822Sfd(cfg,empty,t).inProgress());
    CHECK(d.startVerify(budget(),t).inProgress());
    CHECK(finish(d,b,t).status.ok());
    const auto calls=b.calls;
    cfg.minimumIpgAllowed=false;
    CHECK(!d.startConfigureDp83822Sfd(cfg,budget(),t).inProgress());
    CHECK(d.dp83822SfdSnapshot().trust==ConfigurationTrust::VERIFIED && b.calls==calls);
  }

  // Every direct/indirect frame in the new power and LED paths gets a failure cut.
  for (bool powerCase : {false,true}) {
    unsigned length=1;
    for (unsigned cut=0; cut<=length; ++cut) {
      Bus b; Driver d; ready(d,b,Variant::DP83822H);
      if (cut) { b.fail=static_cast<int>(cut-1); b.uncertain=true; }
      if (powerCase) {
        PowerSettings p; p.passiveSleep=p.maintenanceAdmitted=p.clockLossApproved=p.managementClockAvailable=true;
        p.deepExit=DeepExitSelection::MS_50;
        OperationToken t;
        CHECK(d.startConfigurePower(p,budget(),t).inProgress());
        const auto r=finish(d,b,t);
        CHECK(r.status.ok()==(cut==0));
        CHECK((d.powerSnapshot().trust==ConfigurationTrust::VERIFIED)==(cut==0));
      } else {
        PinSettings p; p.maintenanceAdmitted=p.macStopped=p.outputsQuiesced=p.led1ClockUnused=true;
        p.availableMask=2; p.pins[1]={PinFunction::LED,LedSource::LINK,LedPolarity::ACTIVE_HIGH,LedDrive::HIGH};
        PinResult r;
        const auto status=d.configurePins(p,r,budget().io);
        CHECK(status.ok()==(cut==0));
        CHECK((d.pinsSnapshot().trust==ConfigurationTrust::VERIFIED)==(cut==0));
      }
      if (!cut) length=static_cast<unsigned>(b.trace.size());
    }
  }

  // Cut each frame in an accuracy-aid configuration, including applied-before-error.
  Dp83822SfdSettings cfg{Dp83822SfdPin::GPIO2,Dp83822SfdPin::LED0,2,6,true,true,true,true};
  Bus reference; Driver baseline; ready(baseline,reference,Variant::DP83822I);
  OperationToken t;
  CHECK(baseline.startConfigureDp83822Sfd(cfg,budget(),t).inProgress());
  CHECK(finish(baseline,reference,t).status.ok());
  for (unsigned cut=0; cut<reference.trace.size(); ++cut) {
    for (bool possible : {false,true}) {
      Bus b; Driver d; ready(d,b,Variant::DP83822I);
      b.fail=static_cast<int>(cut); b.uncertain=possible;
      CHECK(d.startConfigureDp83822Sfd(cfg,budget(),t).inProgress());
      const auto r=finish(d,b,t);
      CHECK(!r.status.ok() && !r.persistentRestored);
      const auto calls=b.calls;
      CHECK(d.dp83822SfdSnapshot().trust==ConfigurationTrust::DIRTY && b.calls==calls);
    }
  }

  // Matching staged registers cannot prove the final digital restart happened.
  Bus b; Driver d; ready(d,b,Variant::DP83822H);
  cfg.accuracyAid=false;
  // GPIO2 and LED0 with no accuracy aid. Preflight 9/3, three masked
  // updates with readbacks 27/6, literal and proof 8/2, restart and poll 2/2.
  // Reinstalling an existing INTR/PWRDN policy adds 27 frames in 15 calls.
  for (bool withIrq : {false,true}) for (unsigned scenario=0; scenario<3; ++scenario) {
    Bus bus; Driver phy; ready(phy,bus,Variant::DP83822I);
    if (withIrq) {
      InterruptSettings irq;
      irq.globalEnable=irq.maintenanceAdmitted=irq.pinAvailable=true;
      irq.misr1Mask=3; irq.misr2Mask=2;
      CHECK(phy.startConfigureInterrupts(irq,budget(),t).inProgress());
      CHECK(finish(phy,bus,t).status.ok());
      bus.trace.clear();
    }
    const auto frames=withIrq ? 73U : 46U, calls=withIrq ? 28U : 13U;
    auto allowance=budget();
    allowance.io.maxFrames=scenario==0 ? frames-1 : frames;
    if (scenario==1) allowance.io.deadlineUs=bus.now+1+frames*4+calls*(8+2)+11;
    const auto before=bus.calls;
    CHECK(phy.startConfigureDp83822Sfd(cfg,allowance,t).inProgress());
    const auto outcome=finish(phy,bus,t);
    if (scenario==2) {
      CHECK(outcome.status.ok() && bus.trace.size()==frames && bus.calls==before+calls);
    } else {
      CHECK(outcome.status.is(Err::OPERATION_TIMEOUT) && outcome.status.detail==0);
      CHECK(bus.calls==before && bus.trace.empty() && !outcome.mutationAttempted);
    }
  }
  CHECK(d.startConfigureDp83822Sfd(cfg,budget(),t).inProgress());
  for (unsigned i=0; i<40 && !(d.dp83822SfdSnapshot().observedMask & 0x10U); ++i) { pollOne(d,b,t); }
  CHECK(d.dp83822SfdSnapshot().observedMask & 0x10U);
  CHECK(d.cancel(t).ok() && finish(d,b,t).cleanupOwed);
  if (d.startVerify(budget(),t).inProgress()) { CHECK(!finish(d,b,t).status.ok()); }
  CHECK(d.dp83822SfdSnapshot().trust==ConfigurationTrust::DIRTY);
  CHECK(d.startInitialize({ResetKind::HARD},budget(),t).inProgress());
  CHECK(finish(d,b,t).persistentRestored && d.dp83822SfdSnapshot().trust==ConfigurationTrust::VERIFIED);
  CHECK(d.invalidateDeviceState(InvalidationReason::EXTERNAL_POWER_ON).ok());
  CHECK(d.dp83822SfdSnapshot().trust==ConfigurationTrust::DIRTY);

  // Claim the selector with SFD first, then install an IRQ owner for that source.
  Bus irqBus; Driver irqDriver; ready(irqDriver,irqBus,Variant::DP83822IF);
  cfg.accuracyAid=true;
  CHECK(irqDriver.startConfigureDp83822Sfd(cfg,budget(),t).inProgress());
  CHECK(finish(irqDriver,irqBus,t).status.ok());
  CHECK(irqDriver.interruptSnapshot().selector==InterruptSharedSource::WAKE);
  InterruptSettings irq;
  irq.globalEnable=irq.outputEnable=irq.maintenanceAdmitted=irq.pinAvailable=true;
  irq.sharedSource=InterruptSharedSource::WAKE;
  irq.misr1Mask=3; irq.misr2Mask=2;
  CHECK(irqDriver.startConfigureInterrupts(irq,budget(),t).inProgress());
  CHECK(finish(irqDriver,irqBus,t).status.ok());
  irqBus.words[19]|=0x200;
  cfg.accuracyAid=false;
  CHECK(irqDriver.startConfigureDp83822Sfd(cfg,budget(),t).inProgress());
  CHECK(finish(irqDriver,irqBus,t).status.ok());
  CHECK(irqDriver.evidenceSnapshot().samples[static_cast<unsigned>(EvidenceSource::MISR2)].wakeSeen);
  CHECK(irqBus.vendor[0x4A0]==0 && irqBus.vendor[0x4A1]==0x1000);
  CHECK(irqBus.words[18]==3 && irqBus.words[19]==2 && irqDriver.interruptSnapshot().misr2EnablesKnown);

  // An F grade can relatch FX before restoring copper. Reserve the complete
  // SFD tail before the CR2 write: 9 preflight, 3 RMW/readbacks, literal
  // write/readback and command/poll = 46 frames, plus 27 for copper selection/AN.
  Bus fb; Driver fd;
  auto board=fb.board(Variant::DP83822HF,0,true);
  board.medium=Medium::COPPER; board.dp83822BootMedium=Dp83822BootMedium::FIBER;
  CHECK(fd.bind(board).ok() && fd.startInitialize({},budget(),t).inProgress());
  CHECK(finish(fd,fb,t).status.ok());
  LinkSettings link; link.advertisement.technologyMask=15;
  CHECK(fd.startConfigure(link,budget(),t).inProgress() && finish(fd,fb,t).status.ok());
  CHECK(fd.startConfigureDp83822Sfd(cfg,budget(),t).inProgress() && finish(fd,fb,t).status.ok());
  unsigned prefix=0;
  for (bool shortBudget : {false,true}) {
    fb.reset(); fb.trace.clear();
    CHECK(fd.invalidateDeviceState(InvalidationReason::EXTERNAL_POWER_ON).ok());
    auto allowance=budget();
    if (shortBudget) { allowance.io.maxFrames=prefix+72; }
    CHECK(fd.startInitialize({ResetKind::NONE},allowance,t).inProgress());
    const auto restored=finish(fd,fb,t);
    const auto write=std::find_if(fb.trace.begin(),fb.trace.end(),[](auto f){return effect(f,10,0);});
    if (shortBudget) {
      CHECK(restored.status.is(Err::OPERATION_TIMEOUT) && write==fb.trace.end() && (fb.words[10]&0x4000U));
      CHECK(fb.trace.size()==prefix);
    } else {
      CHECK(restored.status.ok() && write!=fb.trace.end() && write!=fb.trace.begin());
      prefix=static_cast<unsigned>(write-fb.trace.begin()-1);
    }
  }
}

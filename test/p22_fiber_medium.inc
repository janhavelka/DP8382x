// Section 7.4.4 and tables 8-11/84. Check the positioned CR2 write in both
// directions, with explicit board authority and the boot word restored by HARD.
void combinedTransitions() {
  for (const bool limitTime : {false, true}) for (const bool sufficient : {false, true}) {
    Bus b; Driver d; auto c = b.board(Variant::DP83822IF, 1);
    b.bootFiber = false;
    b.rcsr = 0;
    b.sor1 = 0x0CC3;
    b.reset();
    c.dp83822BootMedium = Dp83822BootMedium::COPPER;
    c.dp83822BootInterface = Dp83822BootInterface::MII_25MHZ;
    c.dp83822TransitionAdmitted = true;
    OperationToken token;
    auto allowance = budget();
    // 17 preflight frames, then 3 to select FX, 26 for RMII, 6 for forced mode.
    if (limitTime) {
      const uint64_t beforeSelect = b.now + 17 * 2 + 1;
      allowance.io.deadlineUs = beforeSelect + 35 * 4 + 15 * 8 + 11 + 2 + (sufficient ? 1 : 0);
    } else {
      allowance.io.maxFrames = sufficient ? 52 : 51;
    }
    CHECK(d.bind(c).ok() && d.startInitialize({ResetKind::NONE}, allowance, token).inProgress());
    const auto result = finish(d, b, token);
    if (sufficient) {
      CHECK(result.status.ok() && result.persistentRestored && b.trace.size() == 52);
      CHECK(b.c22[10] == 0x4082 && b.c22[23] == 0x0020 && b.vendor[0x0462] == 0x4300);
    } else {
      CHECK(result.status.is(Err::OPERATION_TIMEOUT) && !result.mutationPossible && !result.cleanupOwed);
      CHECK(b.trace.size() == 17 && b.c22[10] == 0x0082 && b.c22[23] == 0);
    }
  }
}

void mediumTransitions() {
  for (const auto grade : {Variant::DP83822IF, Variant::DP83822HF}) {
    for (const bool bootFiber : {false, true}) {
      // With just the three selection frames left there is no allowance for
      // verification of the target link profile; do not change CR2.
      {
        Bus limited; Driver phy; auto c = limited.board(grade, 0);
        limited.bootFiber = bootFiber;
        limited.sor1 = bootFiber ? 0x0BC3 : 0x0CC3;
        limited.reset();
        c.medium = bootFiber ? Medium::COPPER : Medium::FIBER;
        c.dp83822BootMedium = bootFiber ? Dp83822BootMedium::FIBER : Dp83822BootMedium::COPPER;
        auto shortBudget = budget();
        shortBudget.io.maxFrames = 20; // 17 preflight frames, then three for CR2.
        OperationToken t;
        CHECK(phy.bind(c).ok() && phy.startInitialize({ResetKind::NONE}, shortBudget, t).inProgress());
        const auto stopped = finish(phy, limited, t);
        CHECK(stopped.status.is(Err::OPERATION_TIMEOUT) && !stopped.mutationPossible &&
              limited.c22[10] == (bootFiber ? 0x4082 : 0x0082));
      }
      Bus b; Driver d;
      auto c = b.board(grade, 0);
      b.bootFiber = bootFiber;
      b.sor1 = bootFiber ? 0x0BC3 : 0x0CC3;
      b.reset();
      c.medium = bootFiber ? Medium::COPPER : Medium::FIBER;
      c.dp83822SignalDetectWired = false;
      c.dp83822BootMedium = bootFiber ? Dp83822BootMedium::FIBER : Dp83822BootMedium::COPPER;
      CHECK(d.bind(c).ok());
      for (const auto reset : {ResetKind::NONE, ResetKind::HARD}) {
        const auto begin = b.trace.size();
        CHECK(initialize(d, b, reset));
        const auto obs = d.dp83822MediumSnapshot();
        CHECK(obs.valid && !obs.stale && obs.softwareSelected && obs.medium() == c.medium);
        unsigned transitions = 0;
        for (size_t i = begin + 1; i + 1 < b.trace.size(); ++i) {
          const auto& w = b.trace[i];
          if (w.reg != 10 || w.kind != FrameKind::WRITE || b.trace[i-1].reg != 10 ||
              b.trace[i+1].reg != 10 || ((w.value ^ b.trace[i-1].value) & 0x4000) == 0) { continue; }
          ++transitions;
          CHECK(b.trace[i-1].kind == FrameKind::READ && b.trace[i+1].kind == FrameKind::READ);
          CHECK(w.value == (bootFiber ? 0x0082 : 0x4082));
          CHECK(b.trace[i+1].value == w.value);
        }
        CHECK(transitions == 1);
      }
      // CR3 swap bits describe copper pairs. On fiber they prove no register loss.
      if (c.medium == Medium::FIBER) {
        uint16_t swaps = 0;
        b.c22[11] ^= 0x0060;
        CHECK(d.readClause22(11, swaps, {b.now + 1000, 1}).ok() && swaps == b.c22[11]);
        CHECK(d.isInitialized());
        b.c22[11] ^= 0x0060;
      }
      for (unsigned cut = 0; cut < 5; ++cut) {
        Bus failed; Driver phy;
        auto trial = failed.board(grade, 0);
        trial.medium = c.medium;
        trial.dp83822BootMedium = c.dp83822BootMedium;
        failed.bootFiber = bootFiber;
        failed.sor1 = b.sor1;
        failed.reset();
        OperationToken t;
        CHECK(phy.bind(trial).ok() && phy.startInitialize({ResetKind::NONE}, budget(), t).inProgress());
        while (phy.operationSnapshot().phase != OperationPhase::RESTORE &&
               phy.operationSnapshot().state == OperationState::RUNNING) { phy.pollOperation(t); }
        CHECK(phy.operationSnapshot().phase == OperationPhase::RESTORE);
        if (cut < 3) {
          failed.failFrame = static_cast<int>(failed.trace.size() + cut);
          failed.ambiguous = cut == 1;
        } else if (cut == 3) {
          failed.releaseCall = static_cast<int>(failed.calls);
        } else {
          failed.corruptFrame = static_cast<int>(failed.trace.size() + 2);
        }
        const auto stopped = finish(phy, failed, t);
        CHECK(!stopped.status.ok() && !phy.isInitialized() && !stopped.persistentRestored);
        CHECK(stopped.cleanupOwed == (cut != 0));
        const auto retained = phy.dp83822MediumSnapshot();
        CHECK(!retained.softwareSelected);
        if (cut == 1 || cut == 2) { CHECK(retained.valid && retained.stale && retained.medium() != c.medium); }
        if (cut == 3) { CHECK(retained.valid && retained.stale && retained.medium() == c.medium); }
        if (cut == 4) { CHECK(stopped.mismatch.valid && stopped.mismatch.registerAddress == 10); }
      }
      if (bootFiber) for (const auto declared : {PortMirror::UNSPECIFIED, PortMirror::NORMAL, PortMirror::MIRRORED}) {
        // The driver makes the first copper profile itself. It must follow the board.
        Bus board; Driver phy;
        auto trial = board.board(grade, 0);
        trial.medium = Medium::COPPER;
        trial.dp83822BootMedium = Dp83822BootMedium::FIBER;
        trial.portMirror = declared;
        board.bootFiber = true;
        board.sor1 = 0x0BC3;
        board.reset();
        const bool mirrored = declared == PortMirror::MIRRORED;
        CHECK(phy.bind(trial).ok());
        const auto made = phy.settingsSnapshot();
        CHECK(made.desiredValid && made.desired.crossover.swapPair == mirrored && made.desired.crossover.swapPolarity == mirrored);
        CHECK(initialize(phy, board, ResetKind::HARD));
        CHECK((board.c22[11] & 0x0060) == (mirrored ? 0x0060 : 0x0000));
        CHECK(phy.settingsSnapshot().trust == ConfigurationTrust::VERIFIED);
      }
      const auto calls = b.calls, clocks = b.clocks;
      const auto caps = d.capabilities();
      CHECK(caps.fiberLinkModeMask == 12 && caps.copperLinkModeMask == 15 &&
            caps.linkModeMask == (bootFiber ? 15 : 12));
      CHECK(b.calls == calls && b.clocks == clocks);
      // An outside write withdraws readiness at the next owner observation.
      b.c22[10] ^= 0x4000;
      CHECK(d.observeDp83822Medium({1000000, 1}).ok());
      CHECK(!d.isInitialized() && d.settingsSnapshot().trust == ConfigurationTrust::DIRTY);
    }
  }
}

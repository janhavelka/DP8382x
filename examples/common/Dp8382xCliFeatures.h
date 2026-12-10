/// @file Dp8382xCliFeatures.h
/// @brief Common typed feature dispatch through portable and native owners.
#pragma once

#include "Dp8382xCli.h"
#include "Dp8382xCliDiagnostics.h"
#include "Dp8382xCliControls.h"
#include "Dp8382xCliPins.h"
#include <type_traits>

namespace DP8382x::Cli::owner_detail {
/// @cond INTERNAL

inline bool featureMaintenance(Feature feature) noexcept {
  const auto mode = featureMode(feature);
  return mode == FeatureMode::WRITE || mode == FeatureMode::START || mode == FeatureMode::RESET;
}

// Only typed core member calls are shared with the SDK bridge. The native
// equivalent applies the stopped gate, result slot and reset reservation.
template<class Backend>
class FeatureAccess {
public:
  FeatureAccess(Backend& backend, const Request& request, Receipt& receipt,
                FeatureAttestation grant, void* context) noexcept
      : _backend(backend), _request(request), _receipt(receipt), _grant(grant), _context(context) {}

  const OperationBudget& budget() const noexcept { return _request.budget; }
  Variant variant() const noexcept { return _request.variant; }
  bool attest(uint32_t requested) const {
    return _grant && _grant(_context, _request.feature, requested);
  }

  template<auto Method, class... Inputs>
  Status start(const Inputs&... inputs) {
    if constexpr (std::is_same_v<Backend, Core>) {
      return (_backend.*Method)(inputs..., budget(), _receipt.token);
    } else {
      return _backend.template startFeature<Method>(budget(), _receipt.token, inputs...);
    }
  }

  template<auto Method, class Permit, class... Inputs>
  Status call(const Permit& permit, Inputs&... inputs) {
    if constexpr (std::is_same_v<Backend, Core>) {
      if (_request.feature != Feature::LPI_STOP && !_backend.capabilities().valid) {
        const auto identity = _backend.identitySnapshot();
        if (!identity.stale && identity.acceptance == IdentityAcceptance::REJECTED) return identity.admissionStatus;
        return Status::Error(Err::NOT_INITIALIZED, "Fresh accepted PHY identity required for typed feature");
      }
      return (_backend.*Method)(inputs..., permit);
    } else {
      return _backend.template callFeature<Method>(permit, inputs...);
    }
  }

  template<auto Method, class Output>
  Status read(Output& output) { return call<Method>(budget().io, output); }

  template<auto Method, class Output, class Permit>
  Status readWith(Output& output, const Permit& permit) { return call<Method>(permit, output); }

  template<auto Method, class Options, class Output>
  Status direct(const Options& options, Output& output) { return call<Method>(budget().io, options, output); }

  template<auto Method, class Output>
  Status cached(Output& output) {
    if constexpr (std::is_same_v<Backend, Core>) {
      output = (static_cast<const Core&>(_backend).*Method)();
      return Status::Ok();
    } else {
      return _backend.template featureSnapshot<Method>(output);
    }
  }

private:
  Backend& _backend;
  const Request& _request;
  Receipt& _receipt;
  FeatureAttestation _grant;
  void* _context;
};

template<class Backend>
Status executeFeature(Backend& backend, const Request& request, Receipt& receipt,
                      FeatureAttestation grant, void* context) {
  FeatureAccess<Backend> access(backend, request, receipt, grant, context);
  const auto& args = request.featureArgs;
  auto& fields = receipt.featureFields;
  switch (request.feature) {
#define FEATURE(id, name, minimum, maximum, mode, usage, summary) \
    case Feature::id: return diagnosticFeature(access, Feature::id, args, fields);
#include "Dp8382xCliDiagnosticCommands.inc"
#undef FEATURE
#define FEATURE(id, name, minimum, maximum, mode, usage, summary) \
    case Feature::id: return controlFeature(access, Feature::id, args, fields);
#include "Dp8382xCliControlCommands.inc"
#include "Dp8382xCliFiberCommands.inc"
#undef FEATURE
#define FEATURE(id, name, minimum, maximum, mode, usage, summary) \
    case Feature::id: return pinFeature(access, Feature::id, args, fields);
#include "Dp8382xCliPinCommands.inc"
#undef FEATURE
    case Feature::NONE: break;
  }
  return featureInvalid();
}

/// @brief Project a successfully delivered owner result into the CLI receipt.
/// @param[in] result The immutable terminal value returned by takeResult.
/// @param[out] receipt Result projection; existing fields for other calls are untouched.
inline void copyOperationResult(const OperationResult& result, Receipt& receipt) noexcept {
  receipt.result = result.status;
  receipt.mutationCompleted = result.mutationCompleted;
  receipt.mutationPossible = result.mutationPossible;
  receipt.cleanupOwed = result.cleanupOwed;
  receipt.temporary = result.temporaryMayBeActive;
  receipt.negotiationComplete = result.negotiationComplete;
  receipt.reset = result.reset;
  receipt.commandRequired = result.commandRequired;
  receipt.commandAccepted = result.commandAccepted;
  receipt.protocolComplete = result.protocolComplete;
  receipt.persistentRestored = result.persistentRestored;
  receipt.clockInvalid = result.clockInvalid;
  receipt.straps = result.straps;
}

// Keep exactly one command's evidence alive through delivery and formatting.
// A terminal operation error can still carry valid destructive or partial reads.
template<class Value, class Take, class Format>
Status takeAndFormat(Value* OperationResultOutputs::* member, const Take& take, FeatureFields& out, Format format) {
  Value evidence{};
  OperationResultOutputs outputs{};
  outputs.*member = &evidence;
  const Status delivery = take(outputs);
  if (delivery.ok()) format(evidence, out);
  return delivery;
}

template<class Backend>
Status takeOperationResult(Backend& backend, OperationToken token, Feature feature, Receipt& receipt) {
  OperationResult result{};
  const auto take = [&](const OperationResultOutputs& outputs) {
    const auto delivery = backend.takeResult(token, result, outputs);
    if (delivery.ok()) copyOperationResult(result, receipt);
    return delivery;
  };
  using Outputs = OperationResultOutputs;
  auto& out = receipt.featureFields;
  const auto controlFields = [](const auto& value, FeatureFields& fields) { control_detail::format(value, fields); };
  const auto pinFields = [](const auto& value, FeatureFields& fields) { pin_commands::fields(value, fields); };

  switch (feature) {
    case Feature::NONE: {
      Outputs outputs{};
      outputs.nextPage = &receipt.nextPages;
      return take(outputs);
    }
    case Feature::LOOPBACK_START: case Feature::LOOPBACK_STOP:
      return takeAndFormat(&Outputs::loopback, take, out, diagnostic_detail::loopbackFields);
    case Feature::BIST_START: case Feature::BIST_READ: case Feature::BIST_STOP:
      return takeAndFormat(&Outputs::bist, take, out, [feature](const BistResult& value, FeatureFields& fields) {
        diagnostic_detail::bistFields(value, fields, feature != Feature::BIST_READ || !value.measurementValid);
      });
    case Feature::CABLE_START: case Feature::CABLE_RAW: case Feature::CABLE_READ: case Feature::CABLE_STOP:
    case Feature::CABLE_AUTORUN_READ:
      return takeAndFormat(&Outputs::cable, take, out, diagnostic_detail::cableFields);
    case Feature::CABLE_AUTORUN_CONFIGURE:
      return takeAndFormat(&Outputs::cableAutorun, take, out, diagnostic_detail::autorunFields);
    case Feature::COMPLIANCE_START: case Feature::COMPLIANCE_STOP: case Feature::COLLISION_START:
    case Feature::COLLISION_STOP: case Feature::CALIBRATION_RECOVER:
      return takeAndFormat(&Outputs::electrical, take, out, diagnostic_detail::electricalFields);
    case Feature::IRQ_CONFIGURE: case Feature::IRQ_TEST_START: case Feature::IRQ_TEST_STOP:
      return takeAndFormat(&Outputs::interrupts, take, out, controlFields);
    case Feature::POWER_CONFIGURE:
      return takeAndFormat(&Outputs::power, take, out, controlFields);
    case Feature::EEE_CONFIGURE:
      return takeAndFormat(&Outputs::eee, take, out, [&result](const EeeSnapshot& value, FeatureFields& fields) {
        control_detail::eeeResultFields(value, result.identity.declaredVariant, fields);
      });
    case Feature::WOL_FILTER: case Feature::WOL_CONFIGURE: case Feature::WOL_ACKNOWLEDGE:
      return takeAndFormat(&Outputs::wake, take, out, controlFields);
    case Feature::QUALITY: return takeAndFormat(&Outputs::quality, take, out, pinFields);
    case Feature::ANALOG: return takeAndFormat(&Outputs::analog, take, out, pinFields);
    case Feature::P22_TUNING: return takeAndFormat(&Outputs::analog, take, out, pin_commands::tuningFields);
    default: return take({});
  }
}
/// @endcond
} // namespace DP8382x::Cli::owner_detail

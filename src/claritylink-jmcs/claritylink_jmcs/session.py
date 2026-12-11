"""Drive one receiver generation from an authenticated or explicit replay transport."""
from __future__ import annotations

from dataclasses import replace
from typing import Mapping
from .authentication import AuthenticationProvider, SessionOrigin
from .capabilities import CapabilityMode, CapabilityError, negotiate_host_info
from .info import InfoProfile, build_info
from .receiver import Receiver, ReceiverError
from .session_transport import (CarPlaySessionTransport, ControlRequest, ControlResponse,
                                LabSessionTransport, ReplaySessionTransport, TransportError)
from .trace import SanitizedTrace, TraceEvent


class SessionError(RuntimeError):
    def __init__(self, code: str) -> None:
        self.code = code
        super().__init__(code)


class ReceiverSession:
    def __init__(self, provider: AuthenticationProvider, receiver: Receiver,
                 info_profile: InfoProfile, *, trace: SanitizedTrace | None = None,
                 allow_replay: bool = False,
                 implemented_features: tuple[str, ...] = (),
                 stock_enabled_features: tuple[str, ...] = ()) -> None:
        self.provider = provider
        self.receiver = receiver
        self.info_profile = info_profile
        self.trace = trace if trace is not None else SanitizedTrace()
        self.allow_replay = allow_replay
        self.implemented_features = tuple(implemented_features)
        self.stock_enabled_features = tuple(stock_enabled_features)
        self.transport: CarPlaySessionTransport | None = None
        self.generation: int | None = None
        self._info_sent = False
        self._feature_proposal: tuple[str, ...] | None = None
        self._enabled_features: tuple[str, ...] | None = None
        self._negotiated_displays: tuple[tuple[int, str], ...] = ()
        self._last_type111_request: tuple[tuple[int, int], ...] | None = None

    def open(self, replay_transport: ReplaySessionTransport | None = None) -> None:
        if self.transport is not None:
            raise SessionError("session_already_open")
        self.trace.emit(TraceEvent.AUTH_START, status="begin")
        transport: CarPlaySessionTransport | None = None
        handoff = None
        owns_handoff = False
        try:
            self.provider.initialize()
            expected_generation = self.receiver.generation + 1
            handoff = self.provider.authenticate(expected_generation)
            if handoff.generation != expected_generation or handoff.closed:
                raise SessionError("session_generation_mismatch")
            handoff.claim(expected_generation)
            owns_handoff = True
            if handoff.origin is SessionOrigin.SANITIZED_REPLAY:
                if not self.allow_replay or replay_transport is None:
                    raise SessionError("replay_not_enabled")
                if replay_transport.generation != handoff.generation or replay_transport.session_identifier != handoff.session_identifier:
                    raise SessionError("replay_handoff_mismatch")
                transport: CarPlaySessionTransport = replay_transport
            elif handoff.origin is SessionOrigin.AUTHENTICATED_LAB:
                if replay_transport is not None:
                    raise SessionError("live_replay_mixed")
                transport = LabSessionTransport(handoff)
                if not transport.authenticated:
                    raise SessionError("transport_not_authenticated")
            else:
                raise SessionError("unsupported_session_origin")
            generation = self.receiver.start_session()
            if generation != handoff.generation:
                self.receiver.teardown(generation)
                transport.close()
                raise SessionError("session_generation_mismatch")
            self.generation = generation
            self.transport = transport
            self._feature_proposal = None
            self._enabled_features = None
            self._negotiated_displays = ()
            self._last_type111_request = None
            self.trace.emit(TraceEvent.AUTH_SUCCESS, generation=generation, status="ok")
            self.trace.emit(TraceEvent.SESSION_OPEN, generation=generation)
        except Exception:
            if self.generation is not None:
                self.receiver.teardown(self.generation)
                self.generation = None
            if transport is not None:
                transport.close()
            if handoff is not None and owns_handoff:
                handoff.close()
            self.trace.emit(TraceEvent.AUTH_FAILURE, status="failed")
            self.provider.close()
            raise

    def handle_one(self, timeout: float = 5.0) -> ControlResponse:
        try:
            return self._handle_one(timeout)
        except Exception:
            self.close()
            raise

    def _handle_one(self, timeout: float) -> ControlResponse:
        if self.transport is None or self.generation is None:
            raise SessionError("session_not_open")
        request: ControlRequest = self.transport.read_request(timeout)
        if request.generation != self.generation:
            raise SessionError("stale_control_request")
        self.trace.emit_request(request)
        if request.method == "GET" and request.path == "/info":
            self.trace.emit(TraceEvent.INFO_REQUEST, generation=self.generation)
            if self._info_sent:
                raise SessionError("duplicate_info_request")
            info_profile = self.info_profile
            if "altScreen" not in (self._enabled_features or ()) and info_profile.displays.enabled:
                info_profile = replace(
                    info_profile,
                    displays=replace(info_profile.displays, enabled=False,
                                     mode=CapabilityMode.DISABLED))
            info = build_info(info_profile)
            self.receiver.info_exchanged(self.generation)
            self._info_sent = True
            self._negotiated_displays = tuple(
                (entry["type"], entry["uuid"]) for entry in info["displays"])
            response = ControlResponse(200, info, self.generation)
            self.transport.write_response(response)
            self.trace.emit(TraceEvent.INFO_RESPONSE, generation=self.generation, status="ok")
            return response
        if request.method == "SETUP" and request.path == "/session":
            if "features" in request.body and "streams" not in request.body:
                return self._negotiate_features(request.body)
            if not self._info_sent:
                raise SessionError("info_required")
            self.trace.emit(TraceEvent.SETUP_REQUEST, generation=self.generation)
            streams = request.body.get("streams")
            type111_entries = []
            if isinstance(streams, (list, tuple)):
                type111_entries = [entry for entry in streams
                                   if isinstance(entry, Mapping) and entry.get("type") == 111]
                if type111_entries and not self._type111_prerequisites_satisfied(streams):
                    # Preserve the stock Type110 request/result while declining
                    # the unsupported child. A Type111-only request gets a
                    # protocol error and allocates no receiver resources.
                    primary_or_other = [entry for entry in streams
                                        if not (isinstance(entry, Mapping) and
                                                entry.get("type") == 111)]
                    if primary_or_other:
                        requested_primary = [entry for entry in primary_or_other
                                             if isinstance(entry, Mapping) and entry.get("type") == 110]
                        if self.receiver.primary is not None:
                            same_primary = (
                                len(requested_primary) == 1 and
                                requested_primary[0].get("streamConnectionID") ==
                                self.receiver.primary_id and
                                self.receiver.secondary is None)
                            response = ControlResponse(
                                200 if same_primary else 409,
                                self._current_primary_response(), self.generation)
                        else:
                            result = self.receiver.setup(
                                {"streams": primary_or_other}, self.generation)
                            response = ControlResponse(200, result.fields, self.generation)
                    else:
                        response = ControlResponse(409, {"streams": []}, self.generation)
                    self.transport.write_response(response)
                    self.trace.emit(TraceEvent.SETUP_RESPONSE, generation=self.generation,
                                    status="failed" if response.status != 200 else "ok")
                    return response
                if type111_entries:
                    identity = self._stream_request_identity(streams)
                    if (self.receiver.secondary is not None and
                            identity == self._last_type111_request and
                            self.receiver.last_response is not None):
                        response = ControlResponse(
                            200, self.receiver.last_response.fields, self.generation)
                        self.transport.write_response(response)
                        self.trace.emit(TraceEvent.SETUP_RESPONSE, generation=self.generation,
                                        status="ok")
                        return response
                    # A late child may neither reuse the live primary ID nor
                    # replace its listener with a second primary allocation.
                    primary_conflict = self.receiver.primary is not None and any(
                        kind == 110 or cid == self.receiver.primary_id for kind, cid in identity)
                    if self.receiver.secondary is not None or primary_conflict:
                        response = ControlResponse(409, self._current_primary_response(), self.generation)
                        self.transport.write_response(response)
                        self.trace.emit(TraceEvent.SETUP_RESPONSE, generation=self.generation,
                                        status="failed")
                        return response
                for entry in streams[:16]:
                    if isinstance(entry, Mapping) and entry.get("type") in (110, 111):
                        event = TraceEvent.SETUP_TYPE110 if entry["type"] == 110 else TraceEvent.SETUP_TYPE111
                        self.trace.emit(event, generation=self.generation, stream_type=entry["type"])
            result = self.receiver.setup(request.body, self.generation)
            if type111_entries:
                self._last_type111_request = self._stream_request_identity(streams)
            response = ControlResponse(200, result.fields, self.generation)
            self.transport.write_response(response)
            self.trace.emit(TraceEvent.SETUP_RESPONSE, generation=self.generation, status="ok")
            return response
        raise SessionError("unsupported_control_request")

    def _negotiate_features(self, body: Mapping) -> ControlResponse:
        if self.transport is None or self.generation is None:
            raise SessionError("session_not_open")
        if self._info_sent:
            raise SessionError("feature_negotiation_after_info")
        proposal = body.get("features")
        if (not isinstance(proposal, (list, tuple)) or len(proposal) > 64 or
                any(not isinstance(item, str) or not item for item in proposal)):
            raise SessionError("invalid_feature_proposal")
        requested = tuple(proposal)
        if len(set(requested)) != len(requested):
            raise SessionError("duplicate_feature_proposal")
        if self._feature_proposal is not None:
            if requested != self._feature_proposal:
                raise SessionError("feature_negotiation_conflict")
            assert self._enabled_features is not None
            response = ControlResponse(
                200, {"enabledFeatures": list(self._enabled_features)}, self.generation)
            self.transport.write_response(response)
            self.trace.emit(TraceEvent.SETUP_REQUEST, generation=self.generation)
            self.trace.emit(TraceEvent.SETUP_RESPONSE, generation=self.generation, status="ok")
            return response

        # Synthetic Type111 authority is confined to an explicit sanitized
        # replay. An authenticated lab channel is not a Honda session adapter.
        implemented_features = self.implemented_features
        stock_features = self.stock_enabled_features
        if not (self.allow_replay and isinstance(self.transport, ReplaySessionTransport)):
            implemented_features = tuple(
                item for item in implemented_features if item != "altScreen")
            stock_features = tuple(
                item for item in stock_features if item != "altScreen")
        try:
            negotiated = negotiate_host_info(
                self.info_profile.displays, requested,
                stock_enabled_features=stock_features,
                implemented_features=implemented_features)
        except CapabilityError as exc:
            raise SessionError(exc.args[0]) from exc
        self._feature_proposal = requested
        self._enabled_features = negotiated.enabled_features
        response = ControlResponse(200, negotiated.setup_feature_response, self.generation)
        self.transport.write_response(response)
        self.trace.emit(TraceEvent.SETUP_REQUEST, generation=self.generation)
        self.trace.emit(TraceEvent.SETUP_RESPONSE, generation=self.generation, status="ok")
        return response

    def _type111_prerequisites_satisfied(self, streams: list | tuple) -> bool:
        if (self._enabled_features is None or "altScreen" not in self._enabled_features or
                not self.allow_replay or not isinstance(self.transport, ReplaySessionTransport) or
                not self.info_profile.displays.enabled or
                self.info_profile.displays.mode is not CapabilityMode.SYNTHETIC_LAB):
            return False
        if any(not isinstance(entry, Mapping) or type(entry.get("type")) is not int
               or entry["type"] not in (110, 111)
               for entry in streams):
            return False
        advertised = dict(self._negotiated_displays)
        if (advertised.get(110) != self.info_profile.identity.main_uuid or
                advertised.get(111) != self.info_profile.identity.secondary_uuid or
                advertised.get(110) == advertised.get(111)):
            return False
        type110 = [entry for entry in streams if isinstance(entry, Mapping) and entry.get("type") == 110]
        type111 = [entry for entry in streams if isinstance(entry, Mapping) and entry.get("type") == 111]
        if len(type111) != 1 or len(type110) > 1:
            return False
        cid111 = type111[0].get("streamConnectionID")
        if (isinstance(cid111, bool) or not isinstance(cid111, int) or cid111 <= 0 or
                cid111 >= (1 << 64)):
            return False
        if type110:
            cid110 = type110[0].get("streamConnectionID")
            if (isinstance(cid110, bool) or not isinstance(cid110, int) or cid110 <= 0 or
                    cid110 >= (1 << 64) or cid110 == cid111):
                return False
        return True

    def _current_primary_response(self) -> dict:
        streams = []
        if self.receiver.primary is not None:
            streams.append({"type": 110, "dataPort": self.receiver.primary.port})
        return {"streams": streams}

    @staticmethod
    def _stream_request_identity(streams: list | tuple) -> tuple[tuple[int, int], ...]:
        return tuple(sorted(
            (entry["type"], entry["streamConnectionID"])
            for entry in streams if isinstance(entry, Mapping) and
            entry.get("type") in (110, 111) and
            isinstance(entry.get("streamConnectionID"), int) and
            not isinstance(entry.get("streamConnectionID"), bool)))

    def close(self) -> None:
        generation = self.generation
        transport = self.transport
        self.transport = None
        self.generation = None
        self._info_sent = False
        self._feature_proposal = None
        self._enabled_features = None
        self._negotiated_displays = ()
        self._last_type111_request = None
        try:
            if generation is not None:
                self.receiver.teardown(generation)
                self.trace.emit(TraceEvent.SESSION_TEARDOWN, generation=generation)
        finally:
            try:
                if transport is not None:
                    transport.close()
                    self.trace.emit(TraceEvent.SESSION_CLOSE, generation=generation)
            finally:
                self.provider.close()

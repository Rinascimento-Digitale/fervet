package hub

import (
	"encoding/json"
	"errors"
	"testing"
)

func TestHubConnectUpdateReconnectAndCommand(t *testing.T) {
	// Closed by default when no tokens and allowInsecureDev=false
	closedHub := New(nil)
	if _, err := closedHub.Connect("fervet-01", "any"); !errors.Is(err, ErrUnauthorized) {
		t.Fatalf("expected ErrUnauthorized when tokens empty and insecure dev disabled, got %v", err)
	}

	h := New(map[string]string{"fervet-01": "secret-boiler-123"})

	if _, err := h.Connect("fervet-01", "wrong"); !errors.Is(err, ErrUnauthorized) {
		t.Fatalf("expected ErrUnauthorized, got %v", err)
	}

	ch1, err := h.Connect("fervet-01", "secret-boiler-123")
	if err != nil {
		t.Fatalf("connect failed: %v", err)
	}

	if !h.UpdateState("fervet-01", ch1, DeviceState{
		Driver:           "opentherm",
		Connected:        true,
		CHEnabled:        true,
		DHWEnabled:       true,
		CHActive:         true,
		FlameOn:          true,
		CHSetpointC:      55.0,
		DHWSetpointC:     48.0,
		MaxFlowTempC:     75.0,
		FlowTempC:        53.5,
		ReturnTempC:      45.0,
		DHWTempC:         47.5,
		ModulationPct:    42.0,
		WaterPressureBar: 1.6,
		Status:           "heating",
	}) {
		t.Fatal("expected UpdateState on active connection to succeed")
	}

	// Simulate reconnect: ch1 must be closed and stale updates from ch1 must be rejected
	ch2, err := h.Connect("fervet-01", "secret-boiler-123")
	if err != nil {
		t.Fatalf("reconnect failed: %v", err)
	}
	if _, open := <-ch1; open {
		t.Fatal("expected superseded sendCh ch1 to be closed on reconnect")
	}
	if h.UpdateState("fervet-01", ch1, DeviceState{Status: "idle", CHSetpointC: 30.0}) {
		t.Fatal("expected stale connection ch1 UpdateState to be rejected")
	}

	devs := h.ListDevices()
	if len(devs) != 1 || !devs[0].Online || devs[0].FlowTempC != 53.5 || devs[0].ModulationPct != 42.0 {
		t.Fatalf("unexpected device list: %+v", devs)
	}

	chOn := true
	chSp := 58.0
	dhwSp := 50.0
	if err := h.SendCommand("fervet-01", Command{CHEnabled: &chOn, CHSetpointC: &chSp, DHWSetpointC: &dhwSp}); err != nil {
		t.Fatalf("send command failed: %v", err)
	}

	raw := <-ch2
	var got Command
	if err := json.Unmarshal(raw, &got); err != nil {
		t.Fatalf("unmarshal command: %v", err)
	}
	if got.CHSetpointC == nil || *got.CHSetpointC != 58.0 || got.DHWSetpointC == nil || *got.DHWSetpointC != 50.0 {
		t.Fatalf("unexpected command payload: %s", string(raw))
	}

	h.Disconnect("fervet-01", ch2)
	if err := h.SendCommand("fervet-01", Command{CHSetpointC: &chSp}); !errors.Is(err, ErrDeviceOffline) {
		t.Fatalf("expected ErrDeviceOffline after disconnect, got %v", err)
	}
}

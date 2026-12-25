extends Node2D

var _spinner: Node2D
var _signal_received: bool = false
var _signal_speed: float = 0.0
var _signal_bursts: int = 0
var _frames_seen: int = 0
var _failed: bool = false
var _waiting_free: bool = false


func _fail(message: String) -> void:
	printerr("GDBLOOD_VERIFY_FAIL: ", message)
	_failed = true
	get_tree().quit(1)


func _on_burst_triggered(new_speed: float, total_bursts: int) -> void:
	_signal_received = true
	_signal_speed = new_speed
	_signal_bursts = total_bursts


func _ready() -> void:
	if not ClassDB.class_exists("HelloSpinner"):
		_fail("ClassDB does not contain HelloSpinner")
		return
	if not ClassDB.is_parent_class("HelloSpinner", "Node2D"):
		_fail("HelloSpinner does not inherit Node2D")
		return

	_spinner = ClassDB.instantiate("HelloSpinner")
	if _spinner == null:
		_fail("ClassDB.instantiate('HelloSpinner') returned null")
		return

	# Check default property & revert callbacks.
	var initial_speed: float = _spinner.get("spin_speed")
	if not is_equal_approx(initial_speed, 2.0):
		_fail("expected default spin_speed=2.0, got %s" % initial_speed)
		return
	if not _spinner.property_can_revert("spin_speed"):
		_fail("expected property_can_revert('spin_speed') == true")
		return
	if not is_equal_approx(_spinner.property_get_revert("spin_speed"), 2.0):
		_fail("expected property_get_revert('spin_speed') == 2.0")
		return

	var found_export := false
	var found_target := false
	var found_dynamic := false
	for prop in _spinner.get_property_list():
		if prop.name == "spin_speed" and (prop.usage & PROPERTY_USAGE_EDITOR) != 0 and (prop.usage & PROPERTY_USAGE_STORAGE) != 0:
			found_export = true
		if prop.name == "target_node" and prop.type == TYPE_OBJECT and prop.class_name == "Node2D":
			found_target = true
		if prop.name == "runtime_tag" and prop.type == TYPE_STRING:
			found_dynamic = true
	if not found_export:
		_fail("spin_speed is not exposed as an exported property")
		return
	if not found_target:
		_fail("target_node is not exposed as a typed Node2D Object property")
		return
	if not found_dynamic:
		_fail("runtime_tag dynamic property from get_property_list was not exposed")
		return
	if _spinner.get("runtime_tag") != "blood-v0.1.0":
		_fail("expected runtime_tag='blood-v0.1.0', got %s" % _spinner.get("runtime_tag"))
		return

	_spinner.set("spin_speed", 4.0)
	var updated_speed: float = _spinner.get("spin_speed")
	if not is_equal_approx(updated_speed, 4.0):
		_fail("expected updated spin_speed=4.0, got %s" % updated_speed)
		return

	# Check Object-typed property round-trip.
	_spinner.set("target_node", self)
	if _spinner.get("target_node") != self:
		_fail("expected target_node round-trip to return self")
		return

	# Check to_string override.
	var s := str(_spinner)
	if not s.begins_with("HelloSpinner(speed="):
		_fail("unexpected to_string(): %s" % s)
		return

	_spinner.connect("burst_triggered", _on_burst_triggered)
	add_child(_spinner)

	if not _spinner.call("was_ready_called"):
		_fail("HelloSpinner._ready was not invoked")
		return
	if _spinner.call("get_notification_count") <= 0:
		_fail("expected notification callback count > 0")
		return

	var burst_result: float = _spinner.call("spin_burst", 2.5)
	if not is_equal_approx(burst_result, 10.0):
		_fail("expected spin_burst(2.5)=10.0, got %s" % burst_result)
		return
	if _spinner.call("get_burst_count") != 1:
		_fail("expected get_burst_count()==1, got %s" % _spinner.call("get_burst_count"))
		return
	if not _signal_received:
		_fail("burst_triggered signal was not emitted")
		return
	if not is_equal_approx(_signal_speed, 10.0) or _signal_bursts != 1:
		_fail("unexpected signal payload: (%s, %s)" % [_signal_speed, _signal_bursts])
		return

	if _spinner.get("does_not_exist") != null:
		_fail("expected unknown property read to return null")
		return

	# Exercise full live runtime self-test (RefCounted GdRef, cast_from, Array, Dict, Packed, utility, builtin, slots).
	if not _spinner.call("run_runtime_self_test"):
		_fail("HelloSpinner.run_runtime_self_test() returned false")
		return

	# Verify deterministic pure-Blood simulation loop checksum matches the gdext benchmark node.
	var sim_checksum: float = _spinner.call("sim_step", 10000)
	if not is_equal_approx(sim_checksum, 0.09950171201082):
		_fail("sim_step(10000) checksum mismatch: %s" % sim_checksum)
		return

	# Restore spin_speed after self-test and confirm direct ptrcall works.
	if not is_equal_approx(_spinner.call("get_spin_speed"), 10.0):
		_fail("expected spin_speed to remain 10.0 after self-test")
		return


func _process(_delta: float) -> void:
	if _failed:
		return
	if _waiting_free:
		get_tree().quit(0)
		return
	if _spinner == null:
		return
	_frames_seen += 1
	if _frames_seen >= 5:
		var elapsed: float = _spinner.call("get_elapsed_seconds")
		if elapsed <= 0.0:
			_fail("expected _process elapsed_seconds > 0.0, got %s" % elapsed)
			return
		if _spinner.rotation <= 0.0:
			_fail("expected Node2D.rotation > 0.0 from Blood _process, got %s" % _spinner.rotation)
			return
		var final_speed: float = _spinner.get("spin_speed")
		var final_bursts: int = _spinner.call("get_burst_count")
		var final_rotation: float = _spinner.rotation
		var notif_count: int = _spinner.call("get_notification_count")
		_spinner.queue_free()
		_spinner = null
		_waiting_free = true
		print("GDBLOOD_VERIFY_PASS: spin_speed=%s bursts=%d elapsed=%.4f rotation=%.4f notifs=%d" % [
			final_speed,
			final_bursts,
			elapsed,
			final_rotation,
			notif_count,
		])

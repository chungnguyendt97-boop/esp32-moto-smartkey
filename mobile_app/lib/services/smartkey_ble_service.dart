import 'dart:async';
import 'dart:convert';
import 'dart:io';
import 'dart:typed_data';

import 'package:crypto/crypto.dart';
import 'package:flutter/foundation.dart';
import 'package:flutter_blue_plus/flutter_blue_plus.dart';
import 'package:permission_handler/permission_handler.dart';
import 'package:shared_preferences/shared_preferences.dart';

class BleUuids {
  static final Guid service = Guid('a8f20001-3b7c-4d9a-9f1e-8c6b5d4e3a20');
  static final Guid challenge = Guid('a8f20002-3b7c-4d9a-9f1e-8c6b5d4e3a20');
  static final Guid command = Guid('a8f20003-3b7c-4d9a-9f1e-8c6b5d4e3a20');
  static final Guid status = Guid('a8f20004-3b7c-4d9a-9f1e-8c6b5d4e3a20');
}

class BleCmd {
  static const int unlock = 0x01;
  static const int lock = 0x02;
  static const int start = 0x03;
  static const int findBike = 0x04;
  static const int authPing = 0x05;
  static const int setProx = 0x06;
  static const int changePin = 0x07;
}

class MotoStatus {
  final bool locked;
  final bool ignitionOn;
  final bool engineRunning;
  final bool proxEnabled;
  final int rssi;
  final int unlockRssi;
  final int lockRssi;
  final double batteryVoltage;
  final bool authenticated;
  final String lastEvent;

  const MotoStatus({
    this.locked = true,
    this.ignitionOn = false,
    this.engineRunning = false,
    this.proxEnabled = false,
    this.rssi = -127,
    this.unlockRssi = -62,
    this.lockRssi = -82,
    this.batteryVoltage = 0.0,
    this.authenticated = false,
    this.lastEvent = 'DISCONNECTED',
  });

  factory MotoStatus.fromJson(Map<String, dynamic> json) {
    return MotoStatus(
      locked: (json['locked'] ?? 1) == 1,
      ignitionOn: (json['ign'] ?? 0) == 1,
      engineRunning: (json['eng'] ?? 0) == 1,
      proxEnabled: (json['prox'] ?? 0) == 1,
      rssi: (json['rssi'] as num?)?.toInt() ?? -127,
      unlockRssi: (json['urssi'] as num?)?.toInt() ?? -62,
      lockRssi: (json['lrssi'] as num?)?.toInt() ?? -82,
      batteryVoltage: (json['vbat'] as num?)?.toDouble() ?? 0.0,
      authenticated: (json['auth'] ?? 0) == 1,
      lastEvent: (json['evt'] as String?) ?? '',
    );
  }
}

class SmartkeyBleService extends ChangeNotifier {
  static const _prefPinKey = 'moto_smartkey_pin';
  static const _prefDeviceIdKey = 'moto_smartkey_device_id';

  BluetoothDevice? _device;
  BluetoothCharacteristic? _challengeChar;
  BluetoothCharacteristic? _commandChar;
  BluetoothCharacteristic? _statusChar;

  StreamSubscription<BluetoothConnectionState>? _connSub;
  StreamSubscription<List<int>>? _challengeSub;
  StreamSubscription<List<int>>? _statusSub;
  StreamSubscription<List<ScanResult>>? _scanSub;

  Uint8List? _currentNonce;
  bool _isConnecting = false;
  bool _isScanning = false;
  bool _isConnected = false;
  bool _isBusy = false;

  String _pin = '123456';
  String? _savedDeviceId;
  MotoStatus _status = const MotoStatus();
  final List<String> _logs = <String>[];
  final List<ScanResult> _scanResults = <ScanResult>[];

  bool get isConnecting => _isConnecting;
  bool get isScanning => _isScanning;
  bool get isConnected => _isConnected;
  bool get isBusy => _isBusy;
  String get pin => _pin;
  String? get savedDeviceId => _savedDeviceId;
  String get deviceName => _device?.platformName.isNotEmpty == true
      ? _device!.platformName
      : 'ESP32-MOTO-KEY';
  MotoStatus get status => _status;
  List<String> get logs => List.unmodifiable(_logs);
  List<ScanResult> get scanResults => List.unmodifiable(_scanResults);

  Future<void> init() async {
    final prefs = await SharedPreferences.getInstance();
    _pin = prefs.getString(_prefPinKey) ?? '123456';
    _savedDeviceId = prefs.getString(_prefDeviceIdKey);
    _addLog('Sẵn sàng. Nhấn "Quét & Kết nối" để tìm ESP32-MOTO-KEY.');
    notifyListeners();
  }

  void _addLog(String message) {
    final now = DateTime.now();
    final hh = now.hour.toString().padLeft(2, '0');
    final mm = now.minute.toString().padLeft(2, '0');
    final ss = now.second.toString().padLeft(2, '0');
    _logs.insert(0, '[$hh:$mm:$ss] $message');
    if (_logs.length > 60) {
      _logs.removeLast();
    }
    notifyListeners();
  }

  Future<void> setPinLocal(String newPin) async {
    _pin = newPin;
    final prefs = await SharedPreferences.getInstance();
    await prefs.setString(_prefPinKey, newPin);
    notifyListeners();
  }

  Future<bool> _ensurePermissions() async {
    if (Platform.isAndroid) {
      final statuses = await [
        Permission.bluetoothScan,
        Permission.bluetoothConnect,
        Permission.locationWhenInUse,
      ].request();

      final scanOk = statuses[Permission.bluetoothScan]?.isGranted ?? true;
      final connOk = statuses[Permission.bluetoothConnect]?.isGranted ?? true;
      if (!scanOk || !connOk) {
        _addLog('Thiếu quyền Bluetooth trên Android. Hãy cấp quyền trong Cài đặt.');
        return false;
      }
    }
    return true;
  }

  Future<void> startScanAndAutoConnect({bool autoConnectFirst = true}) async {
    if (_isScanning || _isConnecting) return;
    if (!await _ensurePermissions()) return;

    final adapterState = await FlutterBluePlus.adapterState.first;
    if (adapterState != BluetoothAdapterState.on) {
      _addLog('Bluetooth chưa bật. Vui lòng bật Bluetooth trên điện thoại.');
      return;
    }

    _scanResults.clear();
    _isScanning = true;
    _addLog('Đang quét tìm ESP32-MOTO-KEY...');
    notifyListeners();

    await _scanSub?.cancel();
    _scanSub = FlutterBluePlus.scanResults.listen((results) async {
      _scanResults
        ..clear()
        ..addAll(results);
      notifyListeners();

      if (autoConnectFirst && results.isNotEmpty && !_isConnecting && !_isConnected) {
        ScanResult? preferred;
        for (final r in results) {
          if (_savedDeviceId != null && r.device.remoteId.str == _savedDeviceId) {
            preferred = r;
            break;
          }
        }
        preferred ??= results.first;
        await stopScan();
        await connectToDevice(preferred.device);
      }
    });

    try {
      await FlutterBluePlus.startScan(
        withServices: [BleUuids.service],
        timeout: const Duration(seconds: 8),
      );
    } catch (e) {
      _addLog('Lỗi quét BLE: $e');
    } finally {
      _isScanning = false;
      notifyListeners();
    }
  }

  Future<void> stopScan() async {
    try {
      await FlutterBluePlus.stopScan();
    } catch (_) {}
    _isScanning = false;
    notifyListeners();
  }

  Future<void> connectToDevice(BluetoothDevice device) async {
    if (_isConnecting) return;
    _isConnecting = true;
    _device = device;
    notifyListeners();

    try {
      await _connSub?.cancel();
      _connSub = device.connectionState.listen((state) {
        final nowConnected = (state == BluetoothConnectionState.connected);
        if (_isConnected && !nowConnected) {
          _isConnected = false;
          _status = const MotoStatus(lastEvent: 'DISCONNECTED');
          _addLog('Đã ngắt kết nối BLE.');
          notifyListeners();
        }
      });

      await device.connect(timeout: const Duration(seconds: 10), autoConnect: false);

      if (Platform.isAndroid) {
        try {
          await device.requestMtu(185);
        } catch (_) {}
      }

      final services = await device.discoverServices();
      BluetoothService? targetSvc;
      for (final s in services) {
        if (s.uuid == BleUuids.service) {
          targetSvc = s;
          break;
        }
      }
      if (targetSvc == null) {
        throw Exception('Không tìm thấy GATT Service của ESP32-MOTO-KEY');
      }

      for (final c in targetSvc.characteristics) {
        if (c.uuid == BleUuids.challenge) _challengeChar = c;
        if (c.uuid == BleUuids.command) _commandChar = c;
        if (c.uuid == BleUuids.status) _statusChar = c;
      }

      if (_challengeChar == null || _commandChar == null || _statusChar == null) {
        throw Exception('Thiếu Characteristic bắt buộc trên thiết bị');
      }

      await _challengeSub?.cancel();
      await _challengeChar!.setNotifyValue(true);
      _challengeSub = _challengeChar!.onValueReceived.listen((bytes) {
        if (bytes.isNotEmpty) {
          _currentNonce = Uint8List.fromList(bytes);
        }
      });

      await _statusSub?.cancel();
      await _statusChar!.setNotifyValue(true);
      _statusSub = _statusChar!.onValueReceived.listen(_handleStatusBytes);

      final nonceBytes = await _challengeChar!.read();
      _currentNonce = Uint8List.fromList(nonceBytes);

      final stBytes = await _statusChar!.read();
      _handleStatusBytes(stBytes);

      final prefs = await SharedPreferences.getInstance();
      _savedDeviceId = device.remoteId.str;
      await prefs.setString(_prefDeviceIdKey, _savedDeviceId!);

      _isConnected = true;
      _addLog('Kết nối thành công tới ${device.remoteId.str}');
    } catch (e) {
      _addLog('Kết nối thất bại: $e');
      await disconnect();
    } finally {
      _isConnecting = false;
      notifyListeners();
    }
  }

  void _handleStatusBytes(List<int> bytes) {
    if (bytes.isEmpty) return;
    try {
      final text = utf8.decode(bytes);
      final map = jsonDecode(text) as Map<String, dynamic>;
      final parsed = MotoStatus.fromJson(map);
      final prevEvt = _status.lastEvent;
      _status = parsed;
      if (parsed.lastEvent.isNotEmpty && parsed.lastEvent != prevEvt) {
        _addLog('ESP32: ${parsed.lastEvent} (auth=${parsed.authenticated ? "OK" : "NO"})');
      }
      notifyListeners();
    } catch (_) {}
  }

  Future<void> disconnect() async {
    await _challengeSub?.cancel();
    await _statusSub?.cancel();
    await _connSub?.cancel();
    try {
      await _device?.disconnect();
    } catch (_) {}
    _isConnected = false;
    _challengeChar = null;
    _commandChar = null;
    _statusChar = null;
    _currentNonce = null;
    _status = const MotoStatus();
    notifyListeners();
  }

  Future<bool> sendCommand(int cmdByte, {List<int> extraBytes = const []}) async {
    if (!_isConnected || _commandChar == null || _challengeChar == null) {
      _addLog('Chưa kết nối ESP32.');
      return false;
    }
    if (_pin.length < 4 || _pin.length > 12) {
      _addLog('Mã PIN không hợp lệ (4–12 ký tự).');
      return false;
    }
    if (_isBusy) {
      _addLog('Đang xử lý lệnh trước đó...');
      return false;
    }

    _isBusy = true;
    notifyListeners();

    try {
      final nonceList = await _challengeChar!.read();
      _currentNonce = Uint8List.fromList(nonceList);

      final signedMsg = <int>[cmdByte, ...extraBytes];
      final fullHmacInput = <int>[..._currentNonce!, ...signedMsg];

      final hmac = Hmac(sha256, utf8.encode(_pin));
      final mac = hmac.convert(fullHmacInput).bytes;
      final packet = Uint8List.fromList(<int>[...mac, ...signedMsg]);

      await _commandChar!.write(packet, withoutResponse: false);
      return true;
    } catch (e) {
      _addLog('Lỗi gửi lệnh: $e');
      return false;
    } finally {
      _isBusy = false;
      notifyListeners();
    }
  }

  Future<bool> unlock() => sendCommand(BleCmd.unlock);
  Future<bool> lock() => sendCommand(BleCmd.lock);
  Future<bool> startEngine() => sendCommand(BleCmd.start);
  Future<bool> findBike() => sendCommand(BleCmd.findBike);
  Future<bool> authPing() => sendCommand(BleCmd.authPing);

  Future<bool> setProximity(bool enabled, int unlockRssi, int lockRssi) {
    return sendCommand(
      BleCmd.setProx,
      extraBytes: <int>[
        enabled ? 1 : 0,
        unlockRssi.toUnsigned(8),
        lockRssi.toUnsigned(8),
      ],
    );
  }

  Future<bool> changePin(String newPin) async {
    final ok = await sendCommand(
      BleCmd.changePin,
      extraBytes: utf8.encode(newPin),
    );
    if (ok) {
      await setPinLocal(newPin);
    }
    return ok;
  }

  @override
  void dispose() {
    _scanSub?.cancel();
    _challengeSub?.cancel();
    _statusSub?.cancel();
    _connSub?.cancel();
    super.dispose();
  }
}

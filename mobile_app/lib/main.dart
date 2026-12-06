import 'package:flutter/material.dart';
import 'services/smartkey_ble_service.dart';

void main() {
  WidgetsFlutterBinding.ensureInitialized();
  runApp(const MotoSmartkeyApp());
}

class MotoSmartkeyApp extends StatelessWidget {
  const MotoSmartkeyApp({super.key});

  @override
  Widget build(BuildContext context) {
    return MaterialApp(
      title: 'ESP32 Moto Smartkey',
      debugShowCheckedModeBanner: false,
      theme: ThemeData(
        brightness: Brightness.dark,
        scaffoldBackgroundColor: const Color(0xFF0B111E),
        colorScheme: const ColorScheme.dark(
          primary: Color(0xFF3B82F6),
          secondary: Color(0xFF10B981),
          surface: Color(0xFF131C2E),
        ),
        useMaterial3: true,
      ),
      home: const SmartkeyHomePage(),
    );
  }
}

class SmartkeyHomePage extends StatefulWidget {
  const SmartkeyHomePage({super.key});

  @override
  State<SmartkeyHomePage> createState() => _SmartkeyHomePageState();
}

class _SmartkeyHomePageState extends State<SmartkeyHomePage> {
  final SmartkeyBleService _ble = SmartkeyBleService();
  final TextEditingController _pinCtrl = TextEditingController();
  final TextEditingController _newPinCtrl = TextEditingController();
  final TextEditingController _unlockRssiCtrl = TextEditingController(text: '-62');
  final TextEditingController _lockRssiCtrl = TextEditingController(text: '-82');

  bool _proxEnabled = false;
  bool _syncedFromDevice = false;

  @override
  void initState() {
    super.initState();
    _ble.addListener(_onBleChanged);
    _ble.init().then((_) {
      _pinCtrl.text = _ble.pin;
    });
  }

  void _onBleChanged() {
    if (!_ble.isConnected) {
      _syncedFromDevice = false;
    } else if (!_syncedFromDevice && _ble.status.lastEvent.isNotEmpty) {
      _syncedFromDevice = true;
      _proxEnabled = _ble.status.proxEnabled;
      _unlockRssiCtrl.text = _ble.status.unlockRssi.toString();
      _lockRssiCtrl.text = _ble.status.lockRssi.toString();
    }
    if (mounted) {
      setState(() {});
    }
  }

  @override
  void dispose() {
    _ble.removeListener(_onBleChanged);
    _ble.dispose();
    _pinCtrl.dispose();
    _newPinCtrl.dispose();
    _unlockRssiCtrl.dispose();
    _lockRssiCtrl.dispose();
    super.dispose();
  }

  void _showSnack(String msg) {
    if (!mounted) return;
    ScaffoldMessenger.of(context).showSnackBar(SnackBar(content: Text(msg)));
  }

  Future<void> _confirmStartEngine() async {
    final confirmed = await showDialog<bool>(
      context: context,
      builder: (ctx) => AlertDialog(
        title: const Text('Xác nhận đề máy'),
        content: const Text(
          'Kích xung đề máy (750ms). Hãy đảm bảo xe đang ở số N hoặc đã bóp phanh.',
        ),
        actions: [
          TextButton(
            onPressed: () => Navigator.of(ctx).pop(false),
            child: const Text('Hủy'),
          ),
          FilledButton(
            onPressed: () => Navigator.of(ctx).pop(true),
            child: const Text('Đề máy'),
          ),
        ],
      ),
    );
    if (confirmed == true) {
      await _ble.setPinLocal(_pinCtrl.text.trim());
      await _ble.startEngine();
    }
  }

  Future<void> _saveProximity() async {
    final unl = int.tryParse(_unlockRssiCtrl.text.trim());
    final lck = int.tryParse(_lockRssiCtrl.text.trim());
    if (unl == null || lck == null || (unl - lck) < 6) {
      _showSnack('Ngưỡng mở phải lớn hơn ngưỡng khóa ít nhất 6 dBm.');
      return;
    }
    await _ble.setPinLocal(_pinCtrl.text.trim());
    await _ble.setProximity(_proxEnabled, unl, lck);
  }

  Future<void> _handleChangePin() async {
    final newPin = _newPinCtrl.text.trim();
    if (newPin.length < 4 || newPin.length > 12) {
      _showSnack('PIN mới phải từ 4 đến 12 ký tự.');
      return;
    }
    await _ble.setPinLocal(_pinCtrl.text.trim());
    final ok = await _ble.changePin(newPin);
    if (ok) {
      _pinCtrl.text = newPin;
      _newPinCtrl.clear();
      _showSnack('Đã gửi yêu cầu đổi PIN.');
    }
  }

  Widget _buildCard({required Widget child}) {
    return Container(
      decoration: BoxDecoration(
        color: const Color(0xFF131C2E),
        borderRadius: BorderRadius.circular(16),
        border: Border.all(color: const Color(0xFF22304A)),
      ),
      padding: const EdgeInsets.all(16),
      child: child,
    );
  }

  Widget _buildStatTile(String label, String value) {
    return Expanded(
      child: Container(
        padding: const EdgeInsets.symmetric(vertical: 10, horizontal: 8),
        decoration: BoxDecoration(
          color: const Color(0xFF0D1524),
          borderRadius: BorderRadius.circular(10),
          border: Border.all(color: const Color(0xFF22304A)),
        ),
        child: Column(
          children: [
            Text(
              label,
              style: const TextStyle(fontSize: 11, color: Color(0xFF8B9BB8)),
            ),
            const SizedBox(height: 4),
            Text(
              value,
              style: const TextStyle(fontSize: 15, fontWeight: FontWeight.bold),
            ),
          ],
        ),
      ),
    );
  }

  @override
  Widget build(BuildContext context) {
    final st = _ble.status;
    final connected = _ble.isConnected;
    final isUnlocked = connected && !st.locked;

    final vbatText =
        (connected && st.batteryVoltage > 1.0) ? '${st.batteryVoltage.toStringAsFixed(1)} V' : '-- V';
    final rssiText = (connected && st.rssi > -120) ? '${st.rssi} dBm' : '-- dBm';
    final engText = connected ? (st.engineRunning ? 'ĐANG NỔ' : 'TẮT') : '--';

    return Scaffold(
      appBar: AppBar(
        title: const Text('ESP32 Moto Smartkey'),
        backgroundColor: const Color(0xFF0B111E),
      ),
      body: SafeArea(
        child: ListView(
          padding: const EdgeInsets.all(16),
          children: [
            _buildCard(
              child: Column(
                crossAxisAlignment: CrossAxisAlignment.stretch,
                children: [
                  Row(
                    mainAxisAlignment: MainAxisAlignment.spaceBetween,
                    children: [
                      Expanded(
                        child: Column(
                          crossAxisAlignment: CrossAxisAlignment.start,
                          children: [
                            Text(
                              connected ? _ble.deviceName : 'Chưa kết nối',
                              style: const TextStyle(
                                fontSize: 17,
                                fontWeight: FontWeight.bold,
                              ),
                            ),
                            const SizedBox(height: 2),
                            Text(
                              connected
                                  ? (st.authenticated ? 'Đã xác thực HMAC' : 'Chưa xác thực PIN')
                                  : 'Nhấn nút bên dưới để quét BLE',
                              style: const TextStyle(
                                fontSize: 12,
                                color: Color(0xFF8B9BB8),
                              ),
                            ),
                          ],
                        ),
                      ),
                      Container(
                        padding: const EdgeInsets.symmetric(horizontal: 10, vertical: 6),
                        decoration: BoxDecoration(
                          color: isUnlocked
                              ? const Color(0x2810B981)
                              : const Color(0x28EF4444),
                          borderRadius: BorderRadius.circular(999),
                        ),
                        child: Text(
                          isUnlocked ? 'ĐÃ MỞ KHÓA' : 'ĐANG KHÓA',
                          style: TextStyle(
                            fontSize: 12,
                            fontWeight: FontWeight.bold,
                            color: isUnlocked
                                ? const Color(0xFF34D399)
                                : const Color(0xFFF87171),
                          ),
                        ),
                      ),
                    ],
                  ),
                  const SizedBox(height: 12),
                  Row(
                    children: [
                      _buildStatTile('Ắc quy', vbatText),
                      const SizedBox(width: 8),
                      _buildStatTile('Tín hiệu BLE', rssiText),
                      const SizedBox(width: 8),
                      _buildStatTile('Động cơ', engText),
                    ],
                  ),
                  const SizedBox(height: 12),
                  if (!connected)
                    FilledButton.icon(
                      onPressed: (_ble.isScanning || _ble.isConnecting)
                          ? null
                          : () => _ble.startScanAndAutoConnect(),
                      icon: const Icon(Icons.bluetooth_searching),
                      label: Text(
                        _ble.isScanning
                            ? 'Đang quét BLE...'
                            : (_ble.isConnecting ? 'Đang kết nối...' : 'Quét & Kết nối ESP32'),
                      ),
                    )
                  else
                    OutlinedButton.icon(
                      onPressed: () => _ble.disconnect(),
                      icon: const Icon(Icons.bluetooth_disabled),
                      label: const Text('Ngắt kết nối'),
                    ),
                ],
              ),
            ),
            const SizedBox(height: 12),
            _buildCard(
              child: Column(
                crossAxisAlignment: CrossAxisAlignment.start,
                children: [
                  const Text(
                    'MÃ PIN BẢO MẬT (HMAC-SHA256)',
                    style: TextStyle(
                      fontSize: 12,
                      fontWeight: FontWeight.bold,
                      color: Color(0xFF8B9BB8),
                    ),
                  ),
                  const SizedBox(height: 8),
                  Row(
                    children: [
                      Expanded(
                        child: TextField(
                          controller: _pinCtrl,
                          obscureText: true,
                          keyboardType: TextInputType.number,
                          maxLength: 12,
                          decoration: const InputDecoration(
                            counterText: '',
                            hintText: 'Nhập PIN (mặc định 123456)',
                            filled: true,
                            fillColor: Color(0xFF0D1524),
                            border: OutlineInputBorder(),
                          ),
                        ),
                      ),
                      const SizedBox(width: 8),
                      FilledButton(
                        onPressed: connected
                            ? () async {
                                await _ble.setPinLocal(_pinCtrl.text.trim());
                                await _ble.authPing();
                              }
                            : null,
                        child: const Text('Xác thực'),
                      ),
                    ],
                  ),
                ],
              ),
            ),
            const SizedBox(height: 12),
            _buildCard(
              child: Column(
                crossAxisAlignment: CrossAxisAlignment.start,
                children: [
                  const Text(
                    'ĐIỀU KHIỂN XE',
                    style: TextStyle(
                      fontSize: 12,
                      fontWeight: FontWeight.bold,
                      color: Color(0xFF8B9BB8),
                    ),
                  ),
                  const SizedBox(height: 10),
                  Row(
                    children: [
                      Expanded(
                        child: FilledButton(
                          style: FilledButton.styleFrom(
                            backgroundColor: const Color(0xFF10B981),
                            padding: const EdgeInsets.symmetric(vertical: 16),
                          ),
                          onPressed: connected
                              ? () async {
                                  await _ble.setPinLocal(_pinCtrl.text.trim());
                                  await _ble.unlock();
                                }
                              : null,
                          child: const Text('Mở khóa'),
                        ),
                      ),
                      const SizedBox(width: 10),
                      Expanded(
                        child: FilledButton(
                          style: FilledButton.styleFrom(
                            backgroundColor: const Color(0xFFEF4444),
                            padding: const EdgeInsets.symmetric(vertical: 16),
                          ),
                          onPressed: connected
                              ? () async {
                                  await _ble.setPinLocal(_pinCtrl.text.trim());
                                  await _ble.lock();
                                }
                              : null,
                          child: const Text('Khóa xe'),
                        ),
                      ),
                    ],
                  ),
                  const SizedBox(height: 10),
                  Row(
                    children: [
                      Expanded(
                        child: FilledButton(
                          style: FilledButton.styleFrom(
                            backgroundColor: const Color(0xFFF59E0B),
                            foregroundColor: Colors.black,
                            padding: const EdgeInsets.symmetric(vertical: 16),
                          ),
                          onPressed: connected ? _confirmStartEngine : null,
                          child: const Text('Đề máy'),
                        ),
                      ),
                      const SizedBox(width: 10),
                      Expanded(
                        child: FilledButton(
                          style: FilledButton.styleFrom(
                            backgroundColor: const Color(0xFF25334D),
                            padding: const EdgeInsets.symmetric(vertical: 16),
                          ),
                          onPressed: connected
                              ? () async {
                                  await _ble.setPinLocal(_pinCtrl.text.trim());
                                  await _ble.findBike();
                                }
                              : null,
                          child: const Text('Tìm xe'),
                        ),
                      ),
                    ],
                  ),
                ],
              ),
            ),
            const SizedBox(height: 12),
            _buildCard(
              child: Column(
                crossAxisAlignment: CrossAxisAlignment.start,
                children: [
                  SwitchListTile(
                    contentPadding: EdgeInsets.zero,
                    title: const Text('Tự động mở/khóa (Proximity BLE)'),
                    value: _proxEnabled,
                    onChanged: (v) => setState(() => _proxEnabled = v),
                  ),
                  Row(
                    children: [
                      Expanded(
                        child: TextField(
                          controller: _unlockRssiCtrl,
                          keyboardType: const TextInputType.numberWithOptions(signed: true),
                          decoration: const InputDecoration(
                            labelText: 'Ngưỡng mở (dBm)',
                            filled: true,
                            fillColor: Color(0xFF0D1524),
                            border: OutlineInputBorder(),
                          ),
                        ),
                      ),
                      const SizedBox(width: 8),
                      Expanded(
                        child: TextField(
                          controller: _lockRssiCtrl,
                          keyboardType: const TextInputType.numberWithOptions(signed: true),
                          decoration: const InputDecoration(
                            labelText: 'Ngưỡng khóa (dBm)',
                            filled: true,
                            fillColor: Color(0xFF0D1524),
                            border: OutlineInputBorder(),
                          ),
                        ),
                      ),
                    ],
                  ),
                  const SizedBox(height: 10),
                  SizedBox(
                    width: double.infinity,
                    child: FilledButton(
                      onPressed: connected ? _saveProximity : null,
                      child: const Text('Lưu cấu hình Proximity'),
                    ),
                  ),
                ],
              ),
            ),
            const SizedBox(height: 12),
            _buildCard(
              child: Column(
                crossAxisAlignment: CrossAxisAlignment.start,
                children: [
                  const Text(
                    'ĐỔI MÃ PIN TRÊN ESP32',
                    style: TextStyle(
                      fontSize: 12,
                      fontWeight: FontWeight.bold,
                      color: Color(0xFF8B9BB8),
                    ),
                  ),
                  const SizedBox(height: 8),
                  Row(
                    children: [
                      Expanded(
                        child: TextField(
                          controller: _newPinCtrl,
                          obscureText: true,
                          keyboardType: TextInputType.number,
                          maxLength: 12,
                          decoration: const InputDecoration(
                            counterText: '',
                            hintText: 'PIN mới (4–12 ký tự)',
                            filled: true,
                            fillColor: Color(0xFF0D1524),
                            border: OutlineInputBorder(),
                          ),
                        ),
                      ),
                      const SizedBox(width: 8),
                      FilledButton(
                        onPressed: connected ? _handleChangePin : null,
                        child: const Text('Đổi PIN'),
                      ),
                    ],
                  ),
                ],
              ),
            ),
            const SizedBox(height: 12),
            _buildCard(
              child: Column(
                crossAxisAlignment: CrossAxisAlignment.start,
                children: [
                  const Text(
                    'NHẬT KÝ SỰ KIỆN',
                    style: TextStyle(
                      fontSize: 12,
                      fontWeight: FontWeight.bold,
                      color: Color(0xFF8B9BB8),
                    ),
                  ),
                  const SizedBox(height: 8),
                  Container(
                    width: double.infinity,
                    constraints: const BoxConstraints(maxHeight: 160),
                    padding: const EdgeInsets.all(10),
                    decoration: BoxDecoration(
                      color: const Color(0xFF070B14),
                      borderRadius: BorderRadius.circular(10),
                      border: Border.all(color: const Color(0xFF22304A)),
                    ),
                    child: SingleChildScrollView(
                      child: Text(
                        _ble.logs.join('\n'),
                        style: const TextStyle(
                          fontFamily: 'monospace',
                          fontSize: 12,
                          color: Color(0xFF93C5FD),
                        ),
                      ),
                    ),
                  ),
                ],
              ),
            ),
          ],
        ),
      ),
    );
  }
}

"""
Kart Reset / Set Uygulaması
Modbus RTU üzerinden All-in-One ve Röle kartlarını yapılandırma aracı.
"""

import sys
import os
import time
from datetime import datetime
from serial.tools import list_ports

# ─── Dependency Check ──────────────────────────────────────────────────────────
try:
    from PyQt5.QtWidgets import (
        QApplication, QMainWindow, QWidget, QVBoxLayout, QHBoxLayout,
        QFormLayout, QGroupBox, QLabel, QLineEdit, QComboBox, QSpinBox,
        QPushButton, QTextEdit, QMessageBox, QFileDialog, QFrame, QSizePolicy,
        QListWidget, QListWidgetItem, QCheckBox, QInputDialog
    )
    from PyQt5.QtCore import Qt, QThread, pyqtSignal, pyqtSlot, QObject, QTimer
    from PyQt5.QtGui import QFont, QIcon, QColor, QPalette
except ImportError:
    print("PyQt5 kurulu değil. 'pip install PyQt5' komutunu çalıştırın.")
    sys.exit(1)

try:
    from pymodbus.client import ModbusSerialClient
    from pymodbus.exceptions import ModbusException
except ImportError:
    print("pymodbus kurulu değil. 'pip install pymodbus' komutunu çalıştırın.")
    sys.exit(1)

try:
    import serial.tools.list_ports
except ImportError:
    print("pyserial kurulu değil. 'pip install pyserial' komutunu çalıştırın.")
    sys.exit(1)


# ─── Constants ─────────────────────────────────────────────────────────────────

APP_VERSION = "1.0.0"

BAUD_MAP = {
    9600: 1,
    57600: 2,
    115200: 3,
    460800: 4,
}
BAUD_REVERSE = {v: k for k, v in BAUD_MAP.items()}

WRITE_DELAY = 0.50  # 500ms delay between register writes


# ─── Card Type Classification ──────────────────────────────────────────────────

# Kart tipini seri numarasının İLK 2 hanesine göre sınıflandır
# Seri no örneği: 310200001 → prefix = 31 → AllInOne4Port
CARD_TYPE_RANGES = {
    "AllInOne":  [
        (30, 40),   # AllInOne4Port
        (45, 49),   # AllInOne6Port
        (53, 54),   # AllInOne3Port
        (55, 56),   # AllInOne4PortRelay
        (57, 58),   # AllInOne6PortRelay
        (60, 64),   # AllInLine
    ],
    "Role": [
        (67, 68),   # RelayModule8Port
        (69, 70),   # RelayModule4Port
        (71, 72),   # RelayModule6Port
    ],
}

# Tüm geçerli prefix aralıklarının düz listesi (seri no doğrulama için)
ALL_VALID_RANGES = CARD_TYPE_RANGES["AllInOne"] + CARD_TYPE_RANGES["Role"]


def classify_serial(serial_str):
    """
    Seri numarasının ilk 2 hanesine göre kart tipini döner:
    'AllInOne', 'Role', veya None (bilinmiyor)
    """
    s = str(serial_str).strip()
    if len(s) < 2:
        return None
    try:
        prefix = int(s[:2])
    except ValueError:
        return None
    for card_type, ranges in CARD_TYPE_RANGES.items():
        for lo, hi in ranges:
            if lo <= prefix <= hi:
                return card_type
    return None


def is_valid_serial_for_type(serial_str, card_type):
    """
    Seri numarası verilen kart tipine uygun bir prefix aralığında mı?
    """
    s = str(serial_str).strip()
    if len(s) < 2:
        return False
    try:
        prefix = int(s[:2])
    except ValueError:
        return False
    for lo, hi in CARD_TYPE_RANGES.get(card_type, []):
        if lo <= prefix <= hi:
            return True
    return False


# ─── Dark Theme ────────────────────────────────────────────────────────────────

DARK_STYLE = """
/* ── Base ──────────────────────────────────────────── */
QMainWindow, QWidget {
    background-color: #1a1b26;
    color: #c0caf5;
    font-family: 'Segoe UI', 'Arial', sans-serif;
    font-size: 13px;
}

/* ── Header ────────────────────────────────────────── */
#headerLabel {
    font-size: 20px;
    font-weight: bold;
    color: #7aa2f7;
    padding: 4px 0;
}
#versionLabel {
    font-size: 11px;
    color: #565f89;
    padding-top: 10px;
}

/* ── Group Boxes ───────────────────────────────────── */
QGroupBox {
    background-color: #24283b;
    border: 1px solid #3b4261;
    border-radius: 8px;
    margin-top: 18px;
    padding: 18px 14px 14px 14px;
    font-weight: bold;
    font-size: 13px;
    color: #7aa2f7;
}
QGroupBox::title {
    subcontrol-origin: margin;
    subcontrol-position: top left;
    left: 14px;
    padding: 0 8px;
    background-color: #24283b;
    color: #7aa2f7;
}

/* ── Labels ────────────────────────────────────────── */
QLabel {
    color: #a9b1d6;
    font-size: 12px;
    font-weight: normal;
}

/* ── Inputs ────────────────────────────────────────── */
QLineEdit, QSpinBox {
    background-color: #1a1b26;
    border: 1px solid #3b4261;
    border-radius: 6px;
    padding: 7px 10px;
    color: #c0caf5;
    font-size: 12px;
    selection-background-color: #7aa2f7;
}
QLineEdit:focus, QSpinBox:focus {
    border: 1px solid #7aa2f7;
    background-color: #1f2335;
}
QLineEdit:disabled, QSpinBox:disabled {
    background-color: #16161e;
    color: #565f89;
    border-color: #292e42;
}

/* ── Combo Boxes ───────────────────────────────────── */
QComboBox {
    background-color: #1a1b26;
    border: 1px solid #3b4261;
    border-radius: 6px;
    padding: 7px 10px;
    color: #c0caf5;
    font-size: 12px;
    min-width: 90px;
}
QComboBox:focus {
    border: 1px solid #7aa2f7;
}
QComboBox::drop-down {
    border: none;
    padding-right: 10px;
}
QComboBox::down-arrow {
    image: none;
    border-left: 5px solid transparent;
    border-right: 5px solid transparent;
    border-top: 6px solid #7aa2f7;
    margin-right: 8px;
}
QComboBox QAbstractItemView {
    background-color: #24283b;
    border: 1px solid #3b4261;
    color: #c0caf5;
    selection-background-color: #3b4261;
    selection-color: #7aa2f7;
    outline: none;
}
QComboBox:disabled {
    background-color: #16161e;
    color: #565f89;
    border-color: #292e42;
}

/* ── Buttons ───────────────────────────────────────── */
QPushButton {
    background-color: #3b4261;
    color: #c0caf5;
    border: 1px solid #545c7e;
    border-radius: 6px;
    padding: 8px 18px;
    font-size: 12px;
    font-weight: bold;
}
QPushButton:hover {
    background-color: #545c7e;
    border-color: #7aa2f7;
}
QPushButton:pressed {
    background-color: #292e42;
}
QPushButton:disabled {
    background-color: #292e42;
    color: #565f89;
    border-color: #292e42;
}

/* Named button styles */
#connectBtn {
    background-color: #1f6feb;
    border-color: #388bfd;
    color: #ffffff;
}
#connectBtn:hover {
    background-color: #388bfd;
}
#connectBtn:pressed {
    background-color: #1a5cc7;
}

#primaryBtn {
    background-color: #1a7f37;
    border-color: #238636;
    color: #ffffff;
}
#primaryBtn:hover {
    background-color: #238636;
}
#primaryBtn:pressed {
    background-color: #156b2d;
}

#dangerBtn {
    background-color: #8b1a28;
    border-color: #da3633;
    color: #ffffff;
}
#dangerBtn:hover {
    background-color: #b62324;
}
#dangerBtn:pressed {
    background-color: #6e1520;
}

#refreshBtn {
    padding: 8px 10px;
    font-size: 14px;
    min-width: 36px;
    max-width: 36px;
}

/* ── Text Edit (Log) ──────────────────────────────── */
QTextEdit {
    background-color: #16161e;
    border: 1px solid #3b4261;
    border-radius: 6px;
    padding: 8px;
    color: #c0caf5;
    font-family: 'Consolas', 'Courier New', monospace;
    font-size: 11px;
}

/* ── Status Labels ─────────────────────────────────── */
#statusConnected {
    color: #9ece6a;
    font-weight: bold;
    font-size: 13px;
}
#statusDisconnected {
    color: #f7768e;
    font-weight: bold;
    font-size: 13px;
}

/* ── Scrollbars ────────────────────────────────────── */
QScrollBar:vertical {
    background-color: #1a1b26;
    width: 10px;
    border-radius: 5px;
}
QScrollBar::handle:vertical {
    background-color: #3b4261;
    border-radius: 5px;
    min-height: 30px;
}
QScrollBar::handle:vertical:hover {
    background-color: #545c7e;
}
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical {
    height: 0;
}
QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical {
    background: none;
}
QScrollBar:horizontal {
    background-color: #1a1b26;
    height: 10px;
    border-radius: 5px;
}
QScrollBar::handle:horizontal {
    background-color: #3b4261;
    border-radius: 5px;
    min-width: 30px;
}

/* ── Separator ─────────────────────────────────────── */
#separator {
    background-color: #3b4261;
    min-height: 1px;
    max-height: 1px;
}

/* ── Card panel specific ───────────────────────────── */
#fwVersionLabel {
    color: #bb9af7;
    font-weight: bold;
    font-size: 13px;
}
#derivedIdOk {
    color: #9ece6a;
    font-weight: bold;
    font-size: 13px;
}
#derivedIdError {
    color: #f7768e;
    font-weight: bold;
    font-size: 13px;
}
#derivedIdNone {
    color: #565f89;
    font-size: 12px;
}

/* ── Message Box ───────────────────────────────────── */
QMessageBox {
    background-color: #24283b;
}
QMessageBox QLabel {
    color: #c0caf5;
    font-size: 13px;
}
QMessageBox QPushButton {
    min-width: 80px;
}
"""


# ─── Modbus Worker ─────────────────────────────────────────────────────────────

class ModbusWorker(QObject):
    """Runs Modbus operations in a background QThread."""

    finished = pyqtSignal()
    log_message = pyqtSignal(str, str)      # (message, level)
    scan_log_message = pyqtSignal(str, str) # (message, level) specific to scan
    result_ready = pyqtSignal(str, dict)    # (operation_name, data_dict)

    def __init__(self, client, operation, kwargs):
        super().__init__()
        self.client = client
        self.operation = operation
        self.kwargs = kwargs
        self.is_cancelled = False

    def cancel(self):
        self.is_cancelled = True

    # ── Helpers ────────────────────────────────────────────────────────────

    def _write_reg(self, address, value, slave_id, description, ignore_error=False):
        """Write a single holding register with logging."""
        self.log_message.emit(f"  Reg {address} ← {value} ({description})", "info")
        try:
            result = self.client.write_register(address=address, value=value, device_id=slave_id)
            if hasattr(result, 'isError') and result.isError():
                if ignore_error:
                    self.log_message.emit(f"  ✓ Reg {address} tetiklendi (Yanıt beklenmiyor / Cihaz yeniden başladı)", "success")
                else:
                    raise Exception(f"Reg {address} yazma hatası: {result}")
            elif isinstance(result, Exception):
                if ignore_error:
                    self.log_message.emit(f"  ✓ Reg {address} tetiklendi (Yanıt beklenmiyor / Cihaz yeniden başladı)", "success")
                else:
                    raise result
            else:
                self.log_message.emit(f"  ✓ Reg {address} başarıyla yazıldı", "success")
        except Exception as e:
            if ignore_error:
                self.log_message.emit(f"  ✓ Reg {address} tetiklendi (Yanıt beklenmiyor / Cihaz yeniden başladı)", "success")
            else:
                raise e
        time.sleep(WRITE_DELAY)

    def _read_regs(self, address, count, slave_id):
        """Read holding registers."""
        result = self.client.read_holding_registers(address=address, count=count, device_id=slave_id)
        if hasattr(result, 'isError') and result.isError():
            raise Exception(f"Reg {address} okuma hatası: {result}")
        if isinstance(result, Exception):
            raise result
        if not hasattr(result, 'registers'):
            raise Exception(f"Beklenmeyen yanıt: {result}")
        return result.registers

    # ── Entry Point ────────────────────────────────────────────────────────

    @pyqtSlot()
    def run(self):
        try:
            method = getattr(self, f"op_{self.operation}", None)
            if method:
                method(**self.kwargs)
            else:
                self.log_message.emit(f"Bilinmeyen operasyon: {self.operation}", "error")
        except Exception as e:
            self.log_message.emit(f"HATA: {e}", "error")
        finally:
            self.finished.emit()

    # ── Operations ─────────────────────────────────────────────────────────

    def op_read_firmware(self, slave_id, card_name):
        self.log_message.emit(
            f"Firmware okunuyor — {card_name} (Slave ID: {slave_id})...", "info"
        )
        regs = self._read_regs(4, 1, slave_id)
        fw = regs[0]
        self.log_message.emit(
            f"Firmware versiyon: {fw} — {card_name} (Slave ID: {slave_id})", "success"
        )
        self.result_ready.emit("firmware", {
            "slave_id": slave_id,
            "card_name": card_name,
            "version": fw,
        })

    def op_reset_card(self, slave_id, default_id, card_name):
        self.log_message.emit(
            f"━━━ {card_name} SIFIRLAMA BAŞLADI (Slave ID: {slave_id}) ━━━", "warning"
        )

        self._write_reg(13, 1, slave_id, "Yazma kilidi aç")
        self._write_reg(0, default_id, slave_id, f"Varsayılan ID = {default_id}")
        self._write_reg(1, 1, slave_id, "Baud = 9600")
        self._write_reg(2, 0, slave_id, "Seri No Üst = 0")
        self._write_reg(3, default_id, slave_id, f"Seri No Alt = {default_id}")
        self._write_reg(14, 1, slave_id, "Kaydet", ignore_error=True)

        self.log_message.emit(
            f"━━━ {card_name} SIFIRLAMA TAMAMLANDI ━━━", "success"
        )
        self.result_ready.emit("reset", {
            "card_name": card_name,
            "new_id": default_id,
        })

    def op_set_id_serial(self, slave_id, new_id, baud_value, serial_high,
                         serial_low, card_name, serial_str):
        baud_name = BAUD_REVERSE.get(baud_value, "?") if baud_value is not None else "(değiştirilmiyor)"
        self.log_message.emit(
            f"━━━ {card_name} ID/SN SET BAŞLADI "
            f"(Slave {slave_id} → {new_id}, SN: {serial_str}) ━━━", "warning"
        )

        self._write_reg(13, 1, slave_id, "Yazma kilidi aç")
        self._write_reg(0, new_id, slave_id, f"Yeni ID = {new_id}")
        if baud_value is not None:
            self._write_reg(1, baud_value, slave_id, f"Baud = {baud_name}")
        else:
            self.log_message.emit("  Reg 1 atlandı (Baud değiştirilmiyor)", "info")
        self._write_reg(2, serial_high, slave_id, f"Seri No Üst = {serial_high}")
        self._write_reg(3, serial_low, slave_id, f"Seri No Alt = {serial_low}")

        self._write_reg(14, 1, slave_id, "Kaydet", ignore_error=True)

        self.log_message.emit(f"━━━ {card_name} ID/SN SET TAMAMLANDI ━━━", "success")
        self.result_ready.emit("set", {"card_name": card_name, "new_id": new_id})

    def op_scan_devices(self, scan_range=99, com_port=None):
        self.scan_log_message.emit("━━━ Cihaz Taraması Başladı ━━━", "info")
        self.result_ready.emit("scan_start", {})
        
        # Determine port to use
        port_to_use = com_port
        if not port_to_use and self.client:
            port_to_use = getattr(self.client.comm_params, 'host', None) or getattr(self.client.comm_params, 'port', None)
            if not port_to_use:
                # Fallback if we can't extract port
                port_to_use = self.client.port if hasattr(self.client, 'port') else None

        if not port_to_use:
            self.scan_log_message.emit("Bağlantı bulunamadı ve port seçilmedi.", "error")
            self.result_ready.emit("scan_complete", {"found": []})
            return

        # Temporarily close main client to free the COM port
        was_connected = False
        if self.client and self.client.connected:
            was_connected = True
            self.client.close()

        found_devices = []

        try:
            for baud in [9600, 115200]:
                self.scan_log_message.emit(f"★ {baud} baud ile taranıyor...", "warning")
                
                scanner = ModbusSerialClient(
                    port=port_to_use, 
                    baudrate=baud, 
                    timeout=0.15,
                    retries=0, 
                    bytesize=8, 
                    parity='N', 
                    stopbits=1
                )
                
                if not scanner.connect():
                    self.scan_log_message.emit(f"Port açılamadı ({baud} baud).", "error")
                    continue
                
                for slave_id in range(1, scan_range + 1):
                    if slave_id == 63:
                        continue

                    try:
                        res_ping = scanner.read_holding_registers(address=0, count=1, device_id=slave_id)
                        if not getattr(res_ping, 'isError', lambda: True)() and not isinstance(res_ping, Exception):
                            serial_str = "?"
                            baud_reg = None
                            
                            # Seri no oku (Reg 3 low ve Reg 2 high)
                            res_low = scanner.read_holding_registers(address=3, count=1, device_id=slave_id)
                            if not getattr(res_low, 'isError', lambda: True)() and not isinstance(res_low, Exception) and hasattr(res_low, 'registers'):
                                serial_low = res_low.registers[0]
                                serial_high = 0
                                res_high = scanner.read_holding_registers(address=2, count=1, device_id=slave_id)
                                if not getattr(res_high, 'isError', lambda: True)() and not isinstance(res_high, Exception) and hasattr(res_high, 'registers'):
                                    serial_high = res_high.registers[0]
                                serial_str = str((serial_high << 16) | serial_low)
                            
                            # Baud rate register'ını oku (Reg 1)
                            res_baud = scanner.read_holding_registers(address=1, count=1, device_id=slave_id)
                            if not getattr(res_baud, 'isError', lambda: True)() and not isinstance(res_baud, Exception) and hasattr(res_baud, 'registers'):
                                baud_reg = res_baud.registers[0]  # 1=9600, 2=57600, 3=115200
                            
                            msg = f"► BULUNDU | Baud: {baud} | Slave ID: {slave_id} | Seri No: {serial_str}"
                            self.scan_log_message.emit(msg, "success")
                            found_devices.append({"baud": baud, "id": slave_id, "serial": serial_str, "baud_reg": baud_reg})
                    except Exception:
                        pass
                        
                    time.sleep(0.15)
                    if self.is_cancelled:
                        break
                
                scanner.close()
                if self.is_cancelled:
                    break

                
        except Exception as e:
            self.scan_log_message.emit(f"Tarama sırasında hata: {e}", "error")
        finally:
            if was_connected and self.client:
                self.client.connect()
            
            if self.is_cancelled:
                self.scan_log_message.emit(f"━━━ Tarama Durduruldu. ({len(found_devices)} cihaz bulundu) ━━━", "warning")
            else:
                self.scan_log_message.emit(f"━━━ Tarama Tamamlandı. ({len(found_devices)} cihaz bulundu) ━━━", "info")
            self.result_ready.emit("scan_complete", {"found": found_devices})


# ─── Card Panel Widget ────────────────────────────────────────────────────────

class CardPanel(QGroupBox):
    """UI panel for a single card type (All-in-One or Relay)."""

    def __init__(self, title, default_id, parent=None):
        super().__init__(title, parent)
        self.default_id = default_id
        self.card_name = title
        self._build_ui()

    def _build_ui(self):
        layout = QVBoxLayout()
        layout.setSpacing(8)

        form = QFormLayout()
        form.setVerticalSpacing(10)
        form.setHorizontalSpacing(14)

        # Current Serial Number (for communication) - READ ONLY, tarama ile dolar
        self.current_serial_input = QLineEdit()
        self.current_serial_input.setPlaceholderText("Tarama ile dolar veya elle girin")
        self.current_serial_input.setMaxLength(9)
        self.current_serial_input.setReadOnly(False)
        self.current_serial_input.setToolTip(
            "Tarama ile dolar; elle de girilebilir (9 haneli)."
        )
        form.addRow("Mevcut Seri No:", self.current_serial_input)

        # New Serial Number (for SET operation) - Admin modda görünür
        self._new_serial_label = QLabel("Yeni Seri No:")
        self.serial_input = QLineEdit()
        self.serial_input.setPlaceholderText("9 haneli seri no girin")
        self.serial_input.setMaxLength(9)
        self.serial_input.setToolTip("Cihaza yazılacak yeni seri numarası (tam 9 haneli sayısal)")
        form.addRow(self._new_serial_label, self.serial_input)
        
        self._new_serial_label.hide()
        self.serial_input.hide()

        # Firmware Version
        self.fw_label = QLabel("—")
        self.fw_label.setObjectName("fwVersionLabel")
        form.addRow("FW Versiyon:", self.fw_label)

        # Target baud for SET operation (admin modda görünür)
        self._baud_label = QLabel("Hedef Baud:")
        self.target_baud = QComboBox()
        self.target_baud.addItems(["9600", "115200"])
        self.target_baud.setToolTip("ID/SN Set işleminde ayarlanacak baud rate")
        form.addRow(self._baud_label, self.target_baud)
        # Varsayılan: gizli
        self._baud_label.hide()
        self.target_baud.hide()

        layout.addLayout(form)

        # Separator
        sep = QFrame()
        sep.setObjectName("separator")
        sep.setFrameShape(QFrame.HLine)
        layout.addWidget(sep)

        # Buttons — row 1
        btn_row1 = QHBoxLayout()
        btn_row1.setSpacing(8)

        self.fw_btn = QPushButton("📖 FW Oku")
        self.fw_btn.setToolTip("Firmware versiyonunu oku (Reg 4)")

        self.reset_btn = QPushButton("🔄 Sıfırla")
        self.reset_btn.setObjectName("dangerBtn")
        self.reset_btn.setToolTip("Kartı fabrika ayarlarına sıfırla")

        self.set_btn = QPushButton("⚙ ID/SN Set")
        self.set_btn.setObjectName("primaryBtn")
        self.set_btn.setToolTip("Yeni ID ve seri numara ayarla")
        self.set_btn.hide()  # Varsayılan gizli

        btn_row1.addWidget(self.fw_btn)
        btn_row1.addWidget(self.reset_btn)
        btn_row1.addWidget(self.set_btn)

        layout.addLayout(btn_row1)

        # Self-test placeholder
        self.selftest_btn = QPushButton("🧪 Self Test")
        self.selftest_btn.setEnabled(False)
        self.selftest_btn.setToolTip("Yakında eklenecek")
        layout.addWidget(self.selftest_btn)

        self.setLayout(layout)

    @staticmethod
    def _derive_slave_id(text):
        """Extract last 2 digits (or the full number if shorter) of a serial number as Slave ID."""
        text = text.strip()
        if not text.isdigit():
            return None
        # Son 2 haneyi al (örn: "1" -> 1, "123" -> 23)
        val_str = text[-2:]
        v = int(val_str)
        return v if 1 <= v <= 99 else None

    # ── Public Getters ─────────────────────────────────────────────────────

    def get_slave_id(self):
        """Get the current slave ID derived from current serial number."""
        return self._derive_slave_id(self.current_serial_input.text())

    def get_serial(self):
        return self.serial_input.text().strip()

    def get_derived_id(self):
        return self._derive_slave_id(self.serial_input.text())

    def get_baud_value(self):
        baud = int(self.target_baud.currentText())
        return BAUD_MAP.get(baud, 1)

    def set_buttons_enabled(self, enabled):
        self.fw_btn.setEnabled(enabled)
        self.reset_btn.setEnabled(enabled)
        self.set_btn.setEnabled(enabled)


# ─── Main Window ───────────────────────────────────────────────────────────────

class MainWindow(QMainWindow):
    def __init__(self):
        super().__init__()
        self.client = None
        self.connected = False
        self._worker = None
        self._thread = None
        self._busy = False
        self._aio_source_item = None    # Son tıklanan AIO cihaz listesi öğesi
        self._relay_source_item = None  # Son tıklanan Röle cihaz listesi öğesi
        self._init_ui()
        self.setStyleSheet(DARK_STYLE)
        self._refresh_ports()
        self._log("Uygulama başlatıldı", "info")
        self._log(f"Versiyon: {APP_VERSION}", "info")

    # ── UI Construction ────────────────────────────────────────────────────

    def _init_ui(self):
        self.setWindowTitle("Kart Reset / Set Uygulaması")
        self.setMinimumSize(960, 760)
        self.resize(1020, 820)

        central = QWidget()
        self.setCentralWidget(central)
        root = QVBoxLayout(central)
        root.setSpacing(10)
        root.setContentsMargins(18, 14, 18, 14)

        # ── Header ──
        header_layout = QHBoxLayout()
        h_label = QLabel("🔧 Kart Reset / Set Uygulaması")
        h_label.setObjectName("headerLabel")
        v_label = QLabel(f"v{APP_VERSION}")
        v_label.setObjectName("versionLabel")
        self.admin_check = QCheckBox("🔐 Admin Modu")
        self.admin_check.setToolTip("Admin modunu etkinleştirince gelişmiş ayarlar görünür olur.")
        self.admin_check.setStyleSheet("color: #e0af68; font-weight: bold; font-size: 12px;")
        header_layout.addWidget(h_label)
        header_layout.addStretch()
        header_layout.addWidget(v_label)
        header_layout.addSpacing(16)
        header_layout.addWidget(self.admin_check)
        root.addLayout(header_layout)

        # ── Connection group ──
        conn_group = QGroupBox("📡 Bağlantı Ayarları")
        conn_layout = QHBoxLayout()
        conn_layout.setSpacing(10)

        conn_layout.addWidget(QLabel("COM Port:"))
        self.com_combo = QComboBox()
        self.com_combo.setMinimumWidth(160)
        conn_layout.addWidget(self.com_combo)

        self.refresh_btn = QPushButton("⟳")
        self.refresh_btn.setObjectName("refreshBtn")
        self.refresh_btn.setToolTip("COM portlarını yenile")
        conn_layout.addWidget(self.refresh_btn)

        conn_layout.addWidget(QLabel("Baud Rate:"))
        self.baud_combo = QComboBox()
        self.baud_combo.addItems(["9600", "115200"])
        conn_layout.addWidget(self.baud_combo)

        self.connect_btn = QPushButton("🔌 Bağlan")
        self.connect_btn.setObjectName("connectBtn")
        self.connect_btn.setMinimumWidth(130)
        conn_layout.addWidget(self.connect_btn)

        self.scan_btn = QPushButton("🔍 Tarama")
        self.scan_btn.setMinimumWidth(130)
        conn_layout.addWidget(self.scan_btn)

        conn_layout.addStretch()

        self.status_label = QLabel("● Bağlı Değil")
        self.status_label.setStyleSheet("color: #f7768e; font-weight: bold; font-size: 13px;")
        conn_layout.addWidget(self.status_label)

        conn_group.setLayout(conn_layout)
        root.addWidget(conn_group)

        # ── Card panels ──
        cards_layout = QHBoxLayout()
        cards_layout.setSpacing(14)

        self.aio_panel = CardPanel("All-in-One Kart", default_id=1)
        self.relay_panel = CardPanel("Röle Kart", default_id=2)

        cards_layout.addWidget(self.aio_panel)
        cards_layout.addWidget(self.relay_panel)
        root.addLayout(cards_layout)

        # ── Log group ──
        log_group = QGroupBox("📋 Loglar")
        log_layout = QVBoxLayout()

        log_area = QHBoxLayout()
        log_area.setSpacing(10)

        # Sol: ana log terminali
        self.log_text = QTextEdit()
        self.log_text.setReadOnly(True)
        self.log_text.setMinimumHeight(200)
        log_font = QFont("Consolas", 9)
        self.log_text.setFont(log_font)
        log_area.addWidget(self.log_text, stretch=3)

        # Sağ: bulunan cihazlar listesi
        dev_list_layout = QVBoxLayout()
        dev_list_layout.setSpacing(4)
        dev_list_label = QLabel("📡 Bulunan Cihazlar")
        dev_list_label.setStyleSheet("color: #7aa2f7; font-weight: bold; font-size: 12px;")
        dev_list_layout.addWidget(dev_list_label)

        self.device_list = QListWidget()
        self.device_list.setFont(QFont("Consolas", 9))
        self.device_list.setToolTip("Tarama sonucu bulunan cihazlar. Tıklayınca ilgili panel dolar.")
        self.device_list.setStyleSheet("""
            QListWidget {
                background-color: #1a1b26;
                border: 1px solid #3b4261;
                border-radius: 6px;
                color: #c0caf5;
            }
            QListWidget::item {
                padding: 6px 8px;
                border-bottom: 1px solid #24283b;
            }
            QListWidget::item:hover {
                background-color: #24283b;
            }
            QListWidget::item:selected {
                background-color: #2e3250;
                color: #7aa2f7;
            }
        """)
        dev_list_layout.addWidget(self.device_list)

        clear_dev_btn = QPushButton("🗑 Listeyi Temizle")
        clear_dev_btn.clicked.connect(self.device_list.clear)
        dev_list_layout.addWidget(clear_dev_btn)

        log_area.addLayout(dev_list_layout, stretch=1)
        log_layout.addLayout(log_area)

        log_btns = QHBoxLayout()
        log_btns.setSpacing(10)
        self.clear_log_btn = QPushButton("🗑 Logu Temizle")
        self.export_log_btn = QPushButton("💾 Logu Kaydet")
        log_btns.addWidget(self.clear_log_btn)
        log_btns.addWidget(self.export_log_btn)
        log_btns.addStretch()
        log_layout.addLayout(log_btns)

        log_group.setLayout(log_layout)
        root.addWidget(log_group)

        # ── Signal wiring ──
        self.refresh_btn.clicked.connect(self._refresh_ports)
        self.connect_btn.clicked.connect(self._toggle_connection)
        self.scan_btn.clicked.connect(self._scan_devices)
        self.clear_log_btn.clicked.connect(self.log_text.clear)
        self.export_log_btn.clicked.connect(self._export_log)
        self.device_list.itemClicked.connect(self._on_device_item_clicked)
        self.admin_check.clicked.connect(self._toggle_admin_mode)

        # Card panel button signals
        self.aio_panel.fw_btn.clicked.connect(lambda: self._read_firmware(self.aio_panel))
        self.aio_panel.reset_btn.clicked.connect(lambda: self._reset_card(self.aio_panel))
        self.aio_panel.set_btn.clicked.connect(lambda: self._set_card(self.aio_panel))

        self.relay_panel.fw_btn.clicked.connect(lambda: self._read_firmware(self.relay_panel))
        self.relay_panel.reset_btn.clicked.connect(lambda: self._reset_card(self.relay_panel))
        self.relay_panel.set_btn.clicked.connect(lambda: self._set_card(self.relay_panel))

    def _toggle_admin_mode(self, checked):
        """Admin modu a\u00e7\u0131k/kapal\u0131. A\u00e7\u0131l\u0131rken \u015fifre sorar."""
        if checked:
            pwd, ok = QInputDialog.getText(
                self, "Admin Girişi", "Admin şifresini giriniz:", QLineEdit.Password
            )
            if not ok or pwd != "123457":
                self.admin_check.blockSignals(True)
                self.admin_check.setChecked(False)
                self.admin_check.blockSignals(False)
                if ok:
                    QMessageBox.warning(self, "Hatalı Şifre", "Girdiğiniz şifre yanlış!")
                return
        
        # Checked = True if password correct or turning off
        visible = checked
        for panel in (self.aio_panel, self.relay_panel):
            panel._baud_label.setVisible(visible)
            panel.target_baud.setVisible(visible)
            panel._new_serial_label.setVisible(visible)
            panel.serial_input.setVisible(visible)
            panel.set_btn.setVisible(visible)

    # ── Logging ────────────────────────────────────────────────────────────

    def _log(self, message, level="info", target="main"):
        ts = datetime.now().strftime("%H:%M:%S.%f")[:-3]
        colors = {
            "info":    "#c0caf5",
            "success": "#9ece6a",
            "warning": "#e0af68",
            "error":   "#f7768e",
        }
        icons = {
            "info":    "ℹ",
            "success": "✓",
            "warning": "⚠",
            "error":   "✗",
        }
        color = colors.get(level, "#c0caf5")
        icon = icons.get(level, "")
        self.log_text.append(
            f'<span style="color:#565f89;">[{ts}]</span> '
            f'<span style="color:{color};">{icon} {message}</span>'
        )
        sb = self.log_text.verticalScrollBar()
        sb.setValue(sb.maximum())

    # ── Port Management ────────────────────────────────────────────────────

    def _refresh_ports(self):
        self.com_combo.clear()
        ports = serial.tools.list_ports.comports()
        for p in sorted(ports, key=lambda x: x.device):
            self.com_combo.addItem(f"{p.device}  —  {p.description}", p.device)
        if not ports:
            self.com_combo.addItem("Port bulunamadı", "")
        self._log(f"COM portları tarandı ({len(ports)} port bulundu)", "info")

    # ── Connection ─────────────────────────────────────────────────────────

    def _toggle_connection(self):
        if self.connected:
            self._disconnect()
        else:
            self._connect()

    def _connect(self):
        port = self.com_combo.currentData()
        if not port:
            self._log("Geçerli bir COM port seçiniz!", "error")
            QMessageBox.warning(self, "Hata", "Geçerli bir COM port seçiniz.")
            return

        baudrate = int(self.baud_combo.currentText())

        try:
            self.client = ModbusSerialClient(
                port=port,
                baudrate=baudrate,
                bytesize=8,
                parity='N',
                stopbits=1,
                timeout=1,
            )
            if self.client.connect():
                self.connected = True
                self.connect_btn.setText("⛔ Bağlantıyı Kes")
                self.status_label.setText(f"● Bağlı  ({port} @ {baudrate})")
                self.status_label.setStyleSheet(
                    "color: #9ece6a; font-weight: bold; font-size: 13px;"
                )
                self.com_combo.setEnabled(False)
                self.baud_combo.setEnabled(False)
                self.refresh_btn.setEnabled(False)
                self.scan_btn.setEnabled(True)
                self._log(f"Bağlantı kuruldu: {port} @ {baudrate} baud", "success")
            else:
                self._log(f"Bağlantı kurulamadı: {port}", "error")
                QMessageBox.critical(self, "Bağlantı Hatası",
                                     f"{port} portuna bağlanılamadı.")
        except Exception as e:
            self._log(f"Bağlantı hatası: {e}", "error")
            QMessageBox.critical(self, "Bağlantı Hatası", str(e))

    def _disconnect(self):
        if self.client:
            self.client.close()
            self.client = None
        self.connected = False
        self.connect_btn.setText("🔌 Bağlan")
        self.status_label.setText("● Bağlı Değil")
        self.status_label.setStyleSheet(
            "color: #f7768e; font-weight: bold; font-size: 13px;"
        )
        self.com_combo.setEnabled(True)
        self.baud_combo.setEnabled(True)
        self.refresh_btn.setEnabled(True)
        self._log("Bağlantı kesildi", "warning")

    # ── Guards ─────────────────────────────────────────────────────────────

    def _check_connection(self):
        if not self.connected or not self.client:
            self._log("Önce bağlantı kurunuz!", "error")
            QMessageBox.warning(self, "Bağlantı Hatası",
                                "Lütfen önce bir COM porta bağlanın.")
            return False
        return True

    def _is_busy(self):
        if self._busy:
            self._log("Başka bir işlem devam ediyor, lütfen bekleyin.", "warning")
            return True
        return False

    # ── Worker Launcher ────────────────────────────────────────────────────

    def _run_worker(self, operation, on_result_cb=None, **kwargs):
        """Spin up a ModbusWorker on a QThread."""
        self._busy = True
        self._set_all_buttons(False)

        worker = ModbusWorker(self.client, operation, kwargs)
        thread = QThread()
        worker.moveToThread(thread)

        # Wire signals
        worker.log_message.connect(self._log)
        worker.scan_log_message.connect(lambda msg, lvl: self._log(msg, lvl, "scan"))
        if on_result_cb:
            worker.result_ready.connect(on_result_cb)

        thread.started.connect(worker.run)
        worker.finished.connect(thread.quit)

        def on_thread_finished():
            self._busy = False
            self._worker = None
            self._thread = None
            self._set_all_buttons(True)
            # Schedule cleanup after references are cleared
            worker.deleteLater()
            thread.deleteLater()

        thread.finished.connect(on_thread_finished)

        # Store refs to prevent GC
        self._worker = worker
        self._thread = thread

        thread.start()

    def _set_all_buttons(self, enabled):
        self.aio_panel.set_buttons_enabled(enabled)
        self.relay_panel.set_buttons_enabled(enabled)
        self.scan_btn.setEnabled(enabled)
        self.connect_btn.setEnabled(enabled)
        
        if not self.connected:
            self.com_combo.setEnabled(enabled)
            self.baud_combo.setEnabled(enabled)
            self.refresh_btn.setEnabled(enabled)

    def _clear_active_log(self):
        self.log_text.clear()

    # ── Operations ─────────────────────────────────────────────────────────

    def _read_firmware(self, panel: CardPanel):
        if not self._check_connection() or self._is_busy():
            return

        slave_id = panel.get_slave_id()
        if slave_id is None:
            self._log("Mevcut seri numarası girilmedi veya geçersiz!", "error")
            QMessageBox.warning(self, "Hata",
                                "Lütfen geçerli bir mevcut seri numarası girin.\n"
                                "Son 2 hane 01–99 arasında olmalıdır.")
            return

        def on_result(op, data):
            if op == "firmware" and data.get("card_name") == panel.card_name:
                panel.fw_label.setText(f"v{data['version']}")

        self._run_worker(
            "read_firmware",
            on_result_cb=on_result,
            slave_id=slave_id,
            card_name=panel.card_name,
        )

    def _reset_card(self, panel: CardPanel):
        if not self._check_connection() or self._is_busy():
            return

        current_serial = panel.current_serial_input.text().strip()
        slave_id = panel.get_slave_id()

        if slave_id is None:
            self._log("Mevcut seri numaras\u0131 girilmedi veya ge\u00e7ersiz!", "error")
            QMessageBox.warning(self, "Hata",
                                "L\u00fctfen ge\u00e7erli bir mevcut seri numaras\u0131 girin.\n"
                                "Son 2 hane 01\u201399 aras\u0131nda olmal\u0131d\u0131r.")
            return

        # S\u0131f\u0131rlama i\u00e7in tam 9 haneli seri numaras\u0131 \u015fart\u0131 (ham cihazlar s\u0131f\u0131rlanamaz)
        if len(current_serial) != 9:
            self._log("Mevcut seri numara 9 haneli de\u011fil, s\u0131f\u0131rlama iptal edildi!", "error")
            QMessageBox.warning(self, "Hata",
                                "S\u0131f\u0131rlama yapabilmek i\u00e7in mevcut cihaz\u0131n 9 haneli ge\u00e7erli bir seri numaras\u0131 olmal\u0131d\u0131r.\n"
                                "(Zaten s\u0131f\u0131rlanm\u0131\u015f ham cihazlar\u0131 tekrar s\u0131f\u0131rlayamazs\u0131n\u0131z).")
            return

        # \u2500\u2500 Kart tipine g\u00f6re mevcut seri no (prefix) do\u011frulama \u2500\u2500
        card_type = "AllInOne" if panel is self.aio_panel else "Role"
        
        # Sadece do\u011fru aral\u0131ktaki cihazlar s\u0131f\u0131rlanabilir
        if not is_valid_serial_for_type(current_serial, card_type):
            valid_ranges = ", ".join(f"{lo}-{hi}" for lo, hi in CARD_TYPE_RANGES[card_type])
            self._log(f"S\u0131f\u0131rlama \u00f6ncesi uyu\u015fmazl\u0131k: {current_serial[:2]} tipi {card_type} i\u00e7in ge\u00e7erli de\u011fil!", "error")
            QMessageBox.warning(
                self, "Yanl\u0131\u015f Kart Tipi",
                f"{panel.card_name} paneli \u00fczerinden sadece uyu\u015fan ({card_type}) cihazlar s\u0131f\u0131rlanabilir.\n"
                f"L\u00fctfen do\u011fru paneli kulland\u0131\u011f\u0131n\u0131zdan emin olun.\nGe\u00e7erli ba\u015flang\u0131\u00e7lar: {valid_ranges}"
            )
            return

        default_id = panel.default_id

        reply = QMessageBox.question(
            self,
            "Sıfırlama Onayı",
            f"{panel.card_name} kartı sıfırlanacak!\n\n"
            f"Mevcut Seri No: {panel.current_serial_input.text().strip()}\n"
            f"Mevcut Slave ID: {slave_id}\n"
            f"Sıfırlama sonrası ID: {default_id}\n"
            f"Baud: 9600\n"
            f"Seri No: 0 / {default_id}\n\n"
            f"Devam etmek istiyor musunuz?",
            QMessageBox.Yes | QMessageBox.No,
            QMessageBox.No,
        )
        if reply != QMessageBox.Yes:
            self._log("Sıfırlama iptal edildi", "warning")
            return

        def on_result(op, data):
            if op == "reset" and data.get("card_name") == panel.card_name:
                panel.current_serial_input.clear()
                self._log(
                    f"Sıfırlama tamamlandı — yeni varsayılan ID: {data['new_id']}", "success"
                )
                # ── Liste öğesini kırmızı üstü çizili olarak güncelle ──
                source_item = self._aio_source_item if panel is self.aio_panel else self._relay_source_item
                if source_item is not None:
                    old_dev = source_item.data(Qt.UserRole) or {}
                    old_sn  = old_dev.get("serial", "?")
                    old_id  = old_dev.get("id", "?")
                    old_baud = old_dev.get("baud", "?")

                    def strikethrough(s):
                        return "".join(c + "\u0336" for c in str(s))

                    source_item.setText(
                        f"✗ [RESET] [{old_baud}] ID:{str(old_id):>2}  SN:{strikethrough(old_sn)}"
                    )
                    source_item.setForeground(QColor("#f7768e"))  # kırmızı
                    # Öğeyi tıklanamaz (disabled) yap
                    source_item.setFlags(source_item.flags() & ~Qt.ItemIsEnabled)

        self._run_worker(
            "reset_card",
            on_result_cb=on_result,
            slave_id=slave_id,
            default_id=default_id,
            card_name=panel.card_name,
        )

    def _set_card(self, panel: CardPanel):
        if not self._check_connection() or self._is_busy():
            return

        slave_id = panel.get_slave_id()
        if slave_id is None:
            self._log("Mevcut seri numarası geçersiz!", "error")
            QMessageBox.warning(self, "Hata",
                                "Lütfen geçerli bir mevcut seri numarası girin.\n"
                                "ID karşılığı 1–99 arasında olmalıdır.")
            return

        serial_no = panel.get_serial()
        if not serial_no:
            self._log("Yeni seri numara girilmedi!", "error")
            QMessageBox.warning(self, "Hata", "Lütfen seri numarasını girin.")
            return

        if not serial_no.isdigit():
            self._log("Seri numara sayısal olmalıdır!", "error")
            QMessageBox.warning(self, "Hata",
                                "Seri numarası yalnızca rakamlardan oluşmalıdır.")
            return
        if len(serial_no) != 9:
            self._log("Seri numara 9 haneli olmalıdır!", "error")
            QMessageBox.warning(self, "Hata",
                                "Seri numarası 9 haneli olmalıdır.")
            return
        # ── Kart tipine göre prefix doğrulama ──
        card_type = "AllInOne" if panel is self.aio_panel else "Role"
        if len(serial_no) >= 2 and not is_valid_serial_for_type(serial_no, card_type):
            valid_ranges = ", ".join(f"{lo}-{hi}" for lo, hi in CARD_TYPE_RANGES[card_type])
            self._log(f"Seri no prefix hatası: {serial_no[:2]} tipi {card_type} için geçerli değil!", "error")
            QMessageBox.warning(
                self, "Geçersiz Seri No",
                f"{panel.card_name} için seri no başı (ilk 2 hane) şu aralıklardan birinde olmalı:\n{valid_ranges}"
            )
            return

        derived_id = panel.get_derived_id()
        if derived_id is None:
            self._log("Geçersiz seri numara — ID karşılığı 1–99 arasında olmalı!", "error")
            QMessageBox.warning(
                self, "Hata",
                "Seri numarasının ID karşılığı 1–99 arasında geçerli bir sayı olmalıdır."
            )
            return

        # ── Duplicate check ──
        other = self.relay_panel if panel is self.aio_panel else self.aio_panel
        other_derived = other.get_derived_id()
        if other_derived is not None and other_derived == derived_id:
            self._log(
                f"⚠ UYARI: İki kartın son 2 hanesi aynı! ({derived_id})", "error"
            )
            QMessageBox.critical(
                self,
                "Slave ID Çakışması",
                f"Her iki kartın seri numarasının son 2 hanesi aynı ({derived_id})!\n"
                f"Lütfen farklı seri numaraları kullanın.",
            )
            return

        # Admin modu açık değilse baud register'ına dokunmuyoruz
        if self.admin_check.isChecked():
            baud_value = panel.get_baud_value()
            baud_name = BAUD_REVERSE.get(baud_value, "?")
            baud_line = f"Baud: {baud_name} (Reg 1 yazılacak)"
        else:
            baud_value = None
            baud_line = "Baud: değiştirilmiyor (Reg 1 atlanıyor)"

        serial_int = int(serial_no)
        serial_high = (serial_int >> 16) & 0xFFFF
        serial_low = serial_int & 0xFFFF

        reply = QMessageBox.question(
            self,
            "ID/SN Set Onayı",
            f"{panel.card_name} ayarlanacak!\n\n"
            f"Mevcut Slave ID: {slave_id}\n"
            f"Yeni Slave ID: {derived_id}\n"
            f"Seri No: {serial_no}\n"
            f"  → Reg 2 (Üst): {serial_high}\n"
            f"  → Reg 3 (Alt): {serial_low}\n"
            f"{baud_line}\n\n"
            f"Devam etmek istiyor musunuz?",
            QMessageBox.Yes | QMessageBox.No,
            QMessageBox.No,
        )
        if reply != QMessageBox.Yes:
            self._log("Set işlemi iptal edildi", "warning")
            return

        def on_result(op, data):
            if op == "set" and data.get("card_name") == panel.card_name:
                new_id = data['new_id']
                # Panel’i yeni seri no ile güncelle
                panel.current_serial_input.setText(serial_no)
                self._log(f"Set tamamlandı — yeni Slave ID: {new_id}", "success")

                # ── Liste öğesini güncelle ──
                source_item = self._aio_source_item if panel is self.aio_panel else self._relay_source_item
                if source_item is not None:
                    old_dev = source_item.data(Qt.UserRole) or {}
                    old_sn  = old_dev.get("serial", "?")
                    old_id  = old_dev.get("id", "?")
                    old_baud = old_dev.get("baud", "?")

                    # Unicode \u00fcstc\u00e7izgi efekti i\u00e7in: \u00fcst \u00e7izgi her karakterin \u00fcst\u00fcne eklenir
                    def strikethrough(s):
                        return "".join(c + "\u0336" for c in str(s))

                    # Baud rate'i do\u011frudan yeni ayarlanan baud olarak g\u00f6steriyoruz (baud_name)
                    old_part = f"[{baud_name}] ID:{str(old_id):>2}  SN:{strikethrough(old_sn)}"
                    new_part = f"  \u2192  ID:{str(new_id):>2}  SN:{serial_no}"
                    source_item.setText(f"\u2713 {old_part}{new_part}")
                    source_item.setForeground(QColor("#565f89"))  # soluk renk

                    # Hafizadaki veriyi de g\u00fcncelle (yeni ID, SN ve Baud)
                    updated_dev = dict(old_dev)
                    updated_dev["id"] = new_id
                    updated_dev["serial"] = serial_no
                    updated_dev["baud"] = baud_name
                    updated_dev["baud_reg"] = baud_value
                    source_item.setData(Qt.UserRole, updated_dev)
                    # Referans korunuyor — aynı cihaz üzerinde arka arkaya set yapılabilmeli

        self._run_worker(
            "set_id_serial",
            on_result_cb=on_result,
            slave_id=slave_id,
            new_id=derived_id,
            baud_value=baud_value,
            serial_high=serial_high,
            serial_low=serial_low,
            card_name=panel.card_name,
            serial_str=serial_no,
        )

    def _fix_baud_to_9600(self, slave_id, scan_baud):
        """Bir cihaz\u0131n Baud Rate register'\u0131n\u0131 (Reg 1) 9600 olarak ayarla.
        Ana client ge\u00e7ici olarak kapat\u0131l\u0131r \u2014 Windows'ta serial port exclusive erişim."""
        port = self.com_combo.currentData()
        main_baud = int(self.baud_combo.currentText())

        # 1. Ana ba\u011flant\u0131y\u0131 ge\u00e7ici kapat (port exclusive oldu\u011fundan)
        if self.client:
            self.client.close()
            self.client = None

        tmp = None
        try:
            tmp = ModbusSerialClient(
                port=port, baudrate=scan_baud,
                bytesize=8, parity='N', stopbits=1, timeout=1.0
            )
            if not tmp.connect():
                self._log(f"Slave {slave_id}: Baud d\u00fczeltme ba\u011flant\u0131s\u0131 kurulamad\u0131.", "error")
                return
            
            try:
                tmp.write_register(address=13, value=1, device_id=slave_id)
                time.sleep(0.5)
                tmp.write_register(address=1, value=1, device_id=slave_id)  # 1 = 9600
                time.sleep(0.5)
                res = tmp.write_register(address=14, value=1, device_id=slave_id)  # Kaydet
                time.sleep(0.3)
                
                if hasattr(res, 'isError') and res.isError():
                    self._log(f"\u2713 Slave {slave_id}: Baud 9600'e d\u00fczeltildi (Yan\u0131t yok - normal olabilir).", "success")
                else:
                    self._log(f"\u2713 Slave {slave_id}: Baud 9600'e d\u00fczeltildi.", "success")
            except Exception as inner_e:
                # Yazma s\u0131ras\u0131nda time out olursa bu beklenen bir \u015feydir \u00e7\u00fcnk\u00fc cihaz\u0131n baud rate'i de\u011fi\u015ftirildi
                self._log(f"\u2713 Slave {slave_id}: Baud 9600'e d\u00fczeltildi (Yan\u0131t kesildi: {inner_e})", "success")

        except Exception as e:
            self._log(f"Slave {slave_id}: Baud d\u00fczeltme genel hatas\u0131: {e}", "error")

        finally:
            if tmp:
                try:
                        tmp.close()
                except:
                    pass
                time.sleep(0.2) # Portun tam kapanması için kısa bir süre bekle

            # 2. Ana bağlantıyı her halukarda geri aç
            try:
                self.client = ModbusSerialClient(
                    port=port, baudrate=main_baud,
                    bytesize=8, parity='N', stopbits=1, timeout=1,
                )
                if self.client.connect():
                    self.connected = True
                    self._log(f"\u2713 Ana ba\u011flant\u0131 yeniden kuruldu ({port} @ {main_baud})", "success")
                else:
                    self.connected = False
                    self.client = None
                    self._log("\u2717 Ana ba\u011flant\u0131 yeniden kurulamad\u0131!", "error")
            except Exception as e2:
                self.connected = False
                self.client = None
                self._log(f"\u2717 Ana ba\u011flant\u0131 geri a\u00e7ma hatas\u0131: {e2}", "error")

    def _on_device_item_clicked(self, item):
        """Cihaz listesinden bir \u00f6\u011feye t\u0131klan\u0131nca ilgili paneli doldur."""
        # E\u011fer \u00f6\u011fe pasif (disabled) duruma getirilmi\u015fse t\u0131klamay\u0131 yoksay
        if not (item.flags() & Qt.ItemIsEnabled):
            return

        dev = item.data(Qt.UserRole)
        if not dev:
            return
        serial = dev.get("serial", "?")
        card_type = classify_serial(serial)
        if card_type == "AllInOne":
            self.aio_panel.current_serial_input.setText(serial)
            self._aio_source_item = item
            self._log(f"✓ All-in-One Mevcut SN güncellendi: {serial}", "success")
        elif card_type == "Role":
            self.relay_panel.current_serial_input.setText(serial)
            self._relay_source_item = item
            self._log(f"✓ Röle Mevcut SN güncellendi: {serial}", "success")
        else:
            self._log(f"⚠ SN={serial} bilinmeyen kart tipi, otomatik doldurulamadı.", "warning")

    def _scan_devices(self):
        port = self.com_combo.currentData()
        if not port:
            self._log("Lütfen bir COM port seçin.", "warning")
            QMessageBox.warning(self, "Port Seçilmedi", "Tarama yapmadan önce geçerli bir COM port seçiniz.")
            return
            
        if self._is_busy():
            # Tarama sürecindeyse iptal etmeyi tetikle
            if self._worker and self._worker.operation == "scan_devices":
                self._worker.cancel()
                self.scan_btn.setText("Durduruluyor...")
                self.scan_btn.setEnabled(False)
            return

        self.device_list.clear()
        self._run_worker("scan_devices", self._on_scan_result, scan_range=99, com_port=port)

    def _on_scan_result(self, op_type, data):
        if op_type == "scan_start":
            self.scan_btn.setText("⏹ Taramayı Durdur")
            self.scan_btn.setEnabled(True)
        elif op_type == "scan_complete":
            self.scan_btn.setText("🔍 Tarama")
            self.scan_btn.setEnabled(True)
            found = data.get("found", [])
            summary = f"Tarama tamamlandı. Toplam {len(found)} cihaz bulundu."
            self._log(summary, "info")

            needs_baud_fix = []

            for dev in found:
                serial = dev.get("serial", "?")
                slave_id = dev.get("id")
                baud_reg = dev.get("baud_reg")
                baud_scan = dev.get("baud")

                # Ham cihaz baud kontrolü
                if serial != "?":
                    try:
                        sn_int = int(serial)
                        is_raw = 1 <= sn_int <= 99
                    except ValueError:
                        is_raw = False
                else:
                    is_raw = False

                # Default ID (1 veya 2) + baud 9600 değilse → otomatik düzelt
                is_default_id = slave_id in (1, 2)
                if is_default_id and baud_reg is not None and baud_reg != 1:
                    self._log(
                        f"⚠ Slave {slave_id}: Default ID cihaz — Baud 9600 değil (Reg1={baud_reg}), otomatik düzeltiliyor...",
                        "warning"
                    )
                    self._fix_baud_to_9600(slave_id, baud_scan)
                    # Görüntülemek için baud_scan'i güncelle
                    dev["baud_reg"] = 1

                # Ham SN (1-99) + baud 9600 değilse → kullanıcıya sor (listep)
                if is_raw and not is_default_id and baud_reg is not None and baud_reg != 1:
                    needs_baud_fix.append(dev)
                    self._log(
                        f"⚠ Slave {slave_id}: Ham cihaz (SN={serial}) — Baud 9600 değil (Reg1={baud_reg})",
                        "warning"
                    )

                # Kart tipi etiketi — sıfırlanmış default ID'ler için özel etiket
                card_type = classify_serial(serial)
                if slave_id == 1 and card_type is None:
                    type_label = "Sıfırlanmış All-in-One"
                    item_color = QColor("#e0af68")   # turuncu
                elif slave_id == 2 and card_type is None:
                    type_label = "Sıfırlanmış Röle"
                    item_color = QColor("#e0af68")   # turuncu
                elif card_type == "AllInOne":
                    type_label = "All-in-One"
                    item_color = QColor("#7aa2f7")   # mavi
                elif card_type == "Role":
                    type_label = "Röle"
                    item_color = QColor("#9ece6a")   # yeşil
                else:
                    type_label = "Bilinmiyor"
                    item_color = QColor("#e0af68")   # turuncu

                # Cihaz listesine satır ekle
                label = f"[{baud_scan}] ID:{slave_id:>2}  SN:{serial:<12}  [{type_label}]"
                list_item = QListWidgetItem(label)
                list_item.setData(Qt.UserRole, dev)
                list_item.setForeground(item_color)
                self.device_list.addItem(list_item)

            # Baud düzeltme
            if needs_baud_fix and self.connected and self.client:
                msgs = [f"Slave {d['id']} (SN={d['serial']}, Reg1={d['baud_reg']})" for d in needs_baud_fix]
                reply = QMessageBox.question(
                    self, "Baud Düzeltme",
                    "Aşağıdaki ham cihazların Baud Rate ayarı 9600 değil:\n" +
                    "\n".join(msgs) +
                    "\n\nBaud rate'leri otomatik olarak 9600'e düzeltmek ister misiniz?",
                    QMessageBox.Yes | QMessageBox.No, QMessageBox.Yes,
                )
                if reply == QMessageBox.Yes:
                    for dev in needs_baud_fix:
                        self._fix_baud_to_9600(dev["id"], dev["baud"])

            QMessageBox.information(self, "Tarama Sonucu", summary)

    # ── Log Export ─────────────────────────────────────────────────────────

    def _export_log(self):
        default_name = f"card_log_{datetime.now().strftime('%Y%m%d_%H%M%S')}.txt"
        filename, _ = QFileDialog.getSaveFileName(
            self, "Logu Kaydet", default_name,
            "Text Dosyaları (*.txt);;Tüm Dosyalar (*)"
        )
        if filename:
            try:
                with open(filename, "w", encoding="utf-8") as f:
                    f.write(self.log_text.toPlainText())
                self._log(f"Log kaydedildi: {filename}", "success")
            except Exception as e:
                self._log(f"Log kaydetme hatası: {e}", "error")

    # ── Cleanup ────────────────────────────────────────────────────────────

    def closeEvent(self, event):
        if self._thread and self._thread.isRunning():
            self._thread.quit()
            self._thread.wait(2000)
        if self.connected:
            self._disconnect()
        event.accept()


# ─── Entry Point ───────────────────────────────────────────────────────────────

if __name__ == "__main__":
    app = QApplication(sys.argv)
    app.setStyle("Fusion")       # Cross-platform consistent look
    window = MainWindow()
    window.show()
    sys.exit(app.exec_())

#!/usr/bin/env python3
"""
PID Tuning Plotter - Real-time visualization via Bluetooth Serial
Works with STM32 Micromouse - Shows Setpoint vs Output
"""

import serial
import matplotlib.pyplot as plt
import matplotlib.animation as animation
from collections import deque
import sys

# ═══════════════════════════════════════════
# CONFIGURATION
# ═══════════════════════════════════════════
PORT = 'COM5'           # Change to your COM port (COM3, COM4, COM5, etc on Windows)
                        # On Linux: '/dev/ttyUSB0' or '/dev/ttyACM0'
BAUD = 9600             # Must match STM32 settings
MAX_POINTS = 500        # Number of points to display (more = wider time window)
UPDATE_INTERVAL = 100   # milliseconds between plot updates

# ═══════════════════════════════════════════
# DATA BUFFERS
# ═══════════════════════════════════════════
time_data = deque(maxlen=MAX_POINTS)
setpoint_data = deque(maxlen=MAX_POINTS)
output_data = deque(maxlen=MAX_POINTS)

# ═══════════════════════════════════════════
# SERIAL SETUP
# ═══════════════════════════════════════════
try:
    ser = serial.Serial(PORT, BAUD, timeout=0.1)
    print(f"✓ Connected to {PORT} @ {BAUD} baud")
except Exception as e:
    print(f"✗ Failed to connect to {PORT}")
    print(f"  Error: {e}")
    print("\n  Troubleshooting:")
    print("  1. Check PORT setting (COM3, COM4, etc)")
    print("  2. Ensure HC-05 Bluetooth is paired & connected")
    print("  3. Run: python -m serial.tools.list_ports")
    sys.exit(1)

# ═══════════════════════════════════════════
# MATPLOTLIB SETUP
# ═══════════════════════════════════════════
fig, ax = plt.subplots(figsize=(12, 6))
fig.suptitle('PID Tuning Monitor - Setpoint vs Output', fontsize=14, fontweight='bold')

line_setpoint, = ax.plot([], [], 'b-', label='Setpoint', linewidth=2.5, marker='o', markersize=2)
line_output, = ax.plot([], [], 'r-', label='Output', linewidth=2.5, marker='s', markersize=2)

ax.set_xlabel('Sample Number', fontsize=12)
ax.set_ylabel('Value', fontsize=12)
ax.legend(loc='upper left', fontsize=11, framealpha=0.9)
ax.grid(True, alpha=0.3)

# Status text at bottom
status_text = ax.text(0.5, -0.15, '', transform=ax.transAxes, 
                      ha='center', fontsize=10, family='monospace')

# ═══════════════════════════════════════════
# ANIMATION FUNCTION
# ═══════════════════════════════════════════
frame_count = [0]
last_print_frame = [0]

def animate(frame):
    """Update plot with new data from serial"""
    frame_count[0] += 1
    
    # ─ Read from serial buffer ─
    while ser.in_waiting > 0:
        try:
            line = ser.readline().decode('utf-8', errors='ignore').strip()
            
            # Parse LOG_DATA format: "tick|DATA|PID,setpoint,output,feedback,error\n"
            if 'PID,' in line:
                # Extract the PID data part
                pid_str = line.split('PID,')[1] if 'PID,' in line else ""
                parts = pid_str.split(',')
                
                if len(parts) >= 2:
                    try:
                        setpoint = float(parts[0])
                        output = float(parts[1])
                        
                        time_data.append(len(time_data))
                        setpoint_data.append(setpoint)
                        output_data.append(output)
                        
                        # Print status every 50 frames
                        if frame_count[0] - last_print_frame[0] >= 10:
                            last_print_frame[0] = frame_count[0]
                            print(f"Frame #{frame_count[0]:4d} | SP:{setpoint:7.1f} | OP:{output:7.1f}")
                    except ValueError:
                        pass
        except Exception as e:
            pass
    
    # ─ Update plot ─
    if len(time_data) > 1:
        line_setpoint.set_data(list(time_data), list(setpoint_data))
        line_output.set_data(list(time_data), list(output_data))
        
        # Auto-scale Y axis with padding
        all_data = list(setpoint_data) + list(output_data)
        y_min = min(all_data)
        y_max = max(all_data)
        y_padding = (y_max - y_min) * 0.15
        
        ax.set_xlim(0, MAX_POINTS)
        ax.set_ylim(y_min - y_padding, y_max + y_padding)
        
        # Update status text
        if len(setpoint_data) > 0:
            status_text.set_text(
                f"Points: {len(setpoint_data):3d}  |  "
                f"Setpoint: {float(setpoint_data[-1]):7.1f}  |  "
                f"Output: {float(output_data[-1]):7.1f}"
            )
    
    return line_setpoint, line_output, status_text

# ═══════════════════════════════════════════
# RUN ANIMATION
# ═══════════════════════════════════════════
print("\n📊 Waiting for data...\n")
print("Commands in robot:")
print("  move_forward(100, 300, 0);  // Move 100mm at 300mm/s")
print("\nTo stop: Close this window or Ctrl+C\n")

ani = animation.FuncAnimation(
    fig, animate, 
    interval=UPDATE_INTERVAL, 
    blit=True, 
    cache_frame_data=False
)

try:
    plt.tight_layout()
    plt.show()
except KeyboardInterrupt:
    print("\n✓ Stopped by user")
finally:
    ser.close()
    print("✓ Serial port closed")

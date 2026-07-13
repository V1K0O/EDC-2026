import csv
import os
import re
import time
import serial

# --- CONFIGURATION ---
COM_PORT = "COM3"  # Update to your specific port (e.g., 'COM3' or '/dev/ttyUSB0')
BAUD_RATE = 115200
RECORD_DURATION = 5  # Duration in seconds to record each individual gesture

# Define headers matching the MPU-6500 output order
HEADERS = [
    "timestamp",
    "accel_x",
    "accel_y",
    "accel_z",
    "gyro_x",
    "gyro_y",
    "gyro_z",
]
# ---------------------

try:
    print(f"Attempting to connect to {COM_PORT}...", flush=True)
    ser = serial.Serial(COM_PORT, BAUD_RATE, timeout=1)
    print(f"Successfully connected to {COM_PORT}.", flush=True)
    print("Multi-file Recording Active... Press Ctrl+C inside the terminal to completely stop.\n", flush=True)
    time.sleep(2)  # Give the ESP32 a moment to stabilize

    while True:
        # Prompt user to manually type the letter or name for the file
        user_input = input(
            "Enter the letter or gesture name to record (e.g., 'a', 'b', 'idle'): "
        ).strip()

        if not user_input:
            print("Filename cannot be blank!", flush=True)
            continue

        # Format filename cleanly
        if not user_input.endswith(".csv"):
            file_name = f"{user_input.replace(' ', '_')}.csv"
        else:
            file_name = user_input.replace(" ", "_")

        # Determine if we need to write headers
        file_exists = os.path.exists(file_name)

        print(f"Ready... Start moving for '{file_name}' NOW!", flush=True)

        # Give the serial port a micro-break to sync and flush old data
        time.sleep(0.1)
        ser.reset_input_buffer()

        start_time = time.time()
        samples_saved = 0

        # Open file in append mode
        with open(file_name, mode="a", newline="") as file:
            writer = csv.writer(file)

            if not file_exists:
                writer.writerow(HEADERS)

            # Run data capture window
            while time.time() - start_time < RECORD_DURATION:
                try:
                    line = (
                        ser.readline()
                        .decode("utf-8", errors="ignore")
                        .strip()
                    )

                    # Skip truly empty lines
                    if not line:
                        continue

                    # Regex to find all positive/negative decimal and integer numbers
                    # Extracts values out of 'AccelX: 0.35 | AccelY: -0.80 ...'
                    data = re.findall(r"[-+]?\d*\.\d+|\d+", line)

                    # Validate that we successfully extracted exactly 6 numbers
                    if len(data) == 6:
                        current_time = time.time()
                        data.insert(0, current_time)

                        # Write row to CSV
                        writer.writerow(data)
                        samples_saved += 1

                        print(f"Saved Data: {data}", flush=True)
                    else:
                        # Print raw data if extraction doesn't find exactly 6 metrics
                        print(f"[Warning] Found {len(data)} numeric values. Expected 6. Raw: '{line}'", flush=True)

                except Exception as loop_error:
                    print(f"[Loop Error]: {loop_error}", flush=True)
                    continue

        print(f"Recording window closed. Saved {samples_saved} samples to {file_name}\n", flush=True)

except KeyboardInterrupt:
    print(f"\nMulti-file session stopped by user.", flush=True)
except Exception as e:
    print(f"Connection Error: {e}", flush=True)
finally:
    if "ser" in locals() and ser.is_open:
        ser.close()
        print("Serial connection closed cleanly.", flush=True)
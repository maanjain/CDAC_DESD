import serial
import time

# --- CONFIGURATION ---
PORT = '/dev/ttyUSB0'   # Ensure this matches your port
BAUD_RATE = 921600      # Must match main.c
# ---------------------

def main():
    try:
        ser = serial.Serial(PORT, BAUD_RATE, timeout=0.1)
        print(f"Listening on {PORT} at {BAUD_RATE}...")
        print("PRESS THE BLACK RESET BUTTON ON STM32 NOW!")
        print("------------------------------------------------")
    except Exception as e:
        print(f"Error opening port: {e}")
        return

    while True:
        try:
            # Read all available bytes
            if ser.in_waiting > 0:
                raw_data = ser.read(ser.in_waiting)
                
                # Try to decode text (ignore binary image data errors)
                try:
                    text_data = raw_data.decode('utf-8', errors='ignore')
                    print(text_data, end='')
                except:
                    pass
        except KeyboardInterrupt:
            print("\nExiting...")
            break
            
    ser.close()

if __name__ == "__main__":
    main()

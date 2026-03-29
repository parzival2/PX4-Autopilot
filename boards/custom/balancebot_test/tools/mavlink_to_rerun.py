#!/usr/bin/env python3
"""Stream PX4 MAVLink IMU data to Rerun in real-time.

Connects to PX4 via MAVLink (USB serial), subscribes to:
  - RAW_IMU          — raw accel + gyro + mag
  - SCALED_IMU       — scaled accel + gyro + mag (m/s², rad/s, mT)
  - ATTITUDE_QUATERNION — quaternion + angular rates
  - ATTITUDE         — Euler angles (roll, pitch, yaw)
  - HIGHRES_IMU      — high-resolution IMU (if available)

Visualizes in Rerun:
  - Accel XYZ time-series
  - Gyro XYZ time-series
  - Mag XYZ time-series
  - Euler angles (roll, pitch, yaw)
  - 3D orientation box from quaternion

Usage:
    pip install pymavlink rerun-sdk
    python mavlink_to_rerun.py /dev/ttyACM0
    python mavlink_to_rerun.py udp:14550
    python mavlink_to_rerun.py tcp:127.0.0.1:5760
"""

import argparse
import sys
import time
import math

from pymavlink import mavutil
import rerun as rr


def request_message_interval(conn, msg_id, interval_us):
    """Request a MAVLink message at a specific interval."""
    conn.mav.command_long_send(
        conn.target_system,
        conn.target_component,
        mavutil.mavlink.MAV_CMD_SET_MESSAGE_INTERVAL,
        0,
        msg_id,       # message ID
        interval_us,  # interval in microseconds
        0, 0, 0, 0,
        0,            # response target (0 = default)
    )


def main():
    parser = argparse.ArgumentParser(description="Stream PX4 MAVLink IMU data to Rerun")
    parser.add_argument("connection", help="MAVLink connection string (e.g. /dev/ttyACM0, udp:14550)")
    parser.add_argument("--baud", type=int, default=57600, help="Serial baud rate (default: 57600)")
    parser.add_argument("--rate", type=int, default=50, help="Requested message rate in Hz (default: 50)")
    args = parser.parse_args()

    rr.init("px4_imu_live", spawn=True)

    # Set up static 3D scene
    rr.log("world", rr.ViewCoordinates.RIGHT_HAND_Z_UP, static=True)

    print(f"Connecting to {args.connection}...")
    conn = mavutil.mavlink_connection(args.connection, baud=args.baud)

    print("Waiting for heartbeat...")
    conn.wait_heartbeat()
    print(f"Connected! System {conn.target_system}, Component {conn.target_component}")

    # Request IMU messages at desired rate
    interval_us = int(1e6 / args.rate)
    request_message_interval(conn, mavutil.mavlink.MAVLINK_MSG_ID_RAW_IMU, interval_us)
    request_message_interval(conn, mavutil.mavlink.MAVLINK_MSG_ID_SCALED_IMU, interval_us)
    request_message_interval(conn, mavutil.mavlink.MAVLINK_MSG_ID_ATTITUDE_QUATERNION, interval_us)
    request_message_interval(conn, mavutil.mavlink.MAVLINK_MSG_ID_ATTITUDE, interval_us)
    request_message_interval(conn, mavutil.mavlink.MAVLINK_MSG_ID_HIGHRES_IMU, interval_us)
    print(f"Requested IMU data at {args.rate} Hz")
    print("Press Ctrl+C to stop.\n")

    msg_count = 0
    t0 = None

    try:
        while True:
            msg = conn.recv_match(blocking=True, timeout=5)
            if msg is None:
                print("No message received (timeout)")
                continue

            msg_type = msg.get_type()
            now = time.time()
            if t0 is None:
                t0 = now

            rr.set_time("wall_clock", timestamp=now)

            if msg_type == "RAW_IMU":
                boot_ms = msg.time_usec / 1e6
                rr.set_time("boot_time", timestamp=boot_ms)

                # Raw values (ADC units) — convert to SI
                # Accel: raw is in mG (milliG), convert to m/s²
                ax = msg.xacc / 1000.0 * 9.80665
                ay = msg.yacc / 1000.0 * 9.80665
                az = msg.zacc / 1000.0 * 9.80665
                rr.log("raw/accel/x", rr.Scalars(ax))
                rr.log("raw/accel/y", rr.Scalars(ay))
                rr.log("raw/accel/z", rr.Scalars(az))

                # Gyro: raw is in mrad/s, convert to rad/s
                gx = msg.xgyro / 1000.0
                gy = msg.ygyro / 1000.0
                gz = msg.zgyro / 1000.0
                rr.log("raw/gyro/x", rr.Scalars(gx))
                rr.log("raw/gyro/y", rr.Scalars(gy))
                rr.log("raw/gyro/z", rr.Scalars(gz))

                # Mag: raw is in mGauss / 10
                if msg.xmag != 0 or msg.ymag != 0 or msg.zmag != 0:
                    rr.log("raw/mag/x", rr.Scalars(msg.xmag))
                    rr.log("raw/mag/y", rr.Scalars(msg.ymag))
                    rr.log("raw/mag/z", rr.Scalars(msg.zmag))

                msg_count += 1

            elif msg_type == "SCALED_IMU":
                boot_ms = msg.time_boot_ms / 1e3
                rr.set_time("boot_time", timestamp=boot_ms)

                # Accel in mG -> m/s²
                ax = msg.xacc / 1000.0 * 9.80665
                ay = msg.yacc / 1000.0 * 9.80665
                az = msg.zacc / 1000.0 * 9.80665
                rr.log("scaled/accel/x", rr.Scalars(ax))
                rr.log("scaled/accel/y", rr.Scalars(ay))
                rr.log("scaled/accel/z", rr.Scalars(az))

                # Gyro in mrad/s -> rad/s
                gx = msg.xgyro / 1000.0
                gy = msg.ygyro / 1000.0
                gz = msg.zgyro / 1000.0
                rr.log("scaled/gyro/x", rr.Scalars(gx))
                rr.log("scaled/gyro/y", rr.Scalars(gy))
                rr.log("scaled/gyro/z", rr.Scalars(gz))

                # Mag in mGauss
                if msg.xmag != 0 or msg.ymag != 0 or msg.zmag != 0:
                    rr.log("scaled/mag/x", rr.Scalars(msg.xmag))
                    rr.log("scaled/mag/y", rr.Scalars(msg.ymag))
                    rr.log("scaled/mag/z", rr.Scalars(msg.zmag))

                msg_count += 1

            elif msg_type == "HIGHRES_IMU":
                rr.set_time("boot_time", timestamp=msg.time_usec / 1e6)

                # Already in SI units (m/s², rad/s, Gauss)
                rr.log("highres/accel/x", rr.Scalars(msg.xacc))
                rr.log("highres/accel/y", rr.Scalars(msg.yacc))
                rr.log("highres/accel/z", rr.Scalars(msg.zacc))

                rr.log("highres/gyro/x", rr.Scalars(msg.xgyro))
                rr.log("highres/gyro/y", rr.Scalars(msg.ygyro))
                rr.log("highres/gyro/z", rr.Scalars(msg.zgyro))

                if msg.xmag != 0 or msg.ymag != 0 or msg.zmag != 0:
                    rr.log("highres/mag/x", rr.Scalars(msg.xmag))
                    rr.log("highres/mag/y", rr.Scalars(msg.ymag))
                    rr.log("highres/mag/z", rr.Scalars(msg.zmag))

                rr.log("highres/temperature", rr.Scalars(msg.temperature))
                rr.log("highres/pressure", rr.Scalars(msg.abs_pressure))

                msg_count += 1

            elif msg_type == "ATTITUDE_QUATERNION":
                boot_ms = msg.time_boot_ms / 1e3
                rr.set_time("boot_time", timestamp=boot_ms)

                # Quaternion
                qw, qx, qy, qz = msg.q1, msg.q2, msg.q3, msg.q4
                rr.log("attitude/quat/w", rr.Scalars(qw))
                rr.log("attitude/quat/x", rr.Scalars(qx))
                rr.log("attitude/quat/y", rr.Scalars(qy))
                rr.log("attitude/quat/z", rr.Scalars(qz))

                # Angular rates (rad/s)
                rr.log("attitude/rate/roll", rr.Scalars(msg.rollspeed))
                rr.log("attitude/rate/pitch", rr.Scalars(msg.pitchspeed))
                rr.log("attitude/rate/yaw", rr.Scalars(msg.yawspeed))

                # 3D orientation box
                rr.log(
                    "world/imu",
                    rr.Boxes3D(
                        centers=[[0, 0, 0]],
                        half_sizes=[[0.3, 0.2, 0.05]],
                        quaternions=[rr.Quaternion(xyzw=[qx, qy, qz, qw])],
                        colors=[(30, 120, 255)],
                        fill_mode="solid",
                    ),
                )

                msg_count += 1

            elif msg_type == "ATTITUDE":
                boot_ms = msg.time_boot_ms / 1e3
                rr.set_time("boot_time", timestamp=boot_ms)

                # Euler angles in radians -> degrees for readability
                roll_deg = math.degrees(msg.roll)
                pitch_deg = math.degrees(msg.pitch)
                yaw_deg = math.degrees(msg.yaw)

                rr.log("attitude/euler/roll_deg", rr.Scalars(roll_deg))
                rr.log("attitude/euler/pitch_deg", rr.Scalars(pitch_deg))
                rr.log("attitude/euler/yaw_deg", rr.Scalars(yaw_deg))

                rr.log("attitude/euler/roll_rad", rr.Scalars(msg.roll))
                rr.log("attitude/euler/pitch_rad", rr.Scalars(msg.pitch))
                rr.log("attitude/euler/yaw_rad", rr.Scalars(msg.yaw))

                # Angular rates
                rr.log("attitude/rate/roll", rr.Scalars(msg.rollspeed))
                rr.log("attitude/rate/pitch", rr.Scalars(msg.pitchspeed))
                rr.log("attitude/rate/yaw", rr.Scalars(msg.yawspeed))

                msg_count += 1

            # Print periodic status
            if msg_count > 0 and msg_count % 200 == 0:
                elapsed = now - t0
                hz = msg_count / elapsed if elapsed > 0 else 0
                print(f"  {msg_count} messages ({hz:.1f} msg/s)")

    except KeyboardInterrupt:
        elapsed = time.time() - t0 if t0 else 0
        print(f"\nStopped. {msg_count} messages in {elapsed:.1f}s")


if __name__ == "__main__":
    main()

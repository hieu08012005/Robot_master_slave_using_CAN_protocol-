"""Read-only compatibility check against the user's actual slave source."""
import hashlib
import re
import sys
from pathlib import Path
source = Path(sys.argv[1])
text = source.read_text(encoding="utf-8-sig")
assert '"MOVE %d %d %d %d %d %d %d %d %d"' in text
assert "target[2] = target[1]" in text
assert "Serial.begin(115200)" in text
rows = [tuple(map(int, r)) for r in re.findall(
    r"\{\s*(\d+),\s*(-?\d+),\s*(-?\d+),\s*(-?\d+),\s*(-?\d+),\s*(-?\d+)\s*\}", text)]
assert len(rows) == 8
assert rows == [(0,3,200,83,1,0),(1,60,130,100,-1,0),(2,40,130,100,1,0),
                (3,40,150,83,1,0),(4,9,173,82,1,0),(5,5,160,82,1,0),
                (6,8,171,82,1,0),(7,8,171,84,1,0)]
bounds = [(-80,97),(-30,30),(-30,30),(-43,67),(-73,91),(-77,78),(-74,89),(-76,87)]
for (_, lo, hi, zero, direction, _), (minimum, maximum) in zip(rows,bounds):
    for robot_angle in range(minimum,maximum+1):
        servo_angle = zero + direction*robot_angle
        assert lo <= servo_angle <= hi and 0 <= servo_angle <= 180
print("PASS: source MOVE parser, baud, shoulder sync, HOME and all bounded servo angles")
print("Slave source SHA256:", hashlib.sha256(source.read_bytes()).hexdigest())

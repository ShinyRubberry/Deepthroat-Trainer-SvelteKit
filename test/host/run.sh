#!/bin/sh
# Host tests. No board, no PlatformIO, no radio, about two seconds.
#   test_trainer_math.cpp  the depth maths
#   test_trainer_session.cpp the run's ordering: holds, reps, breaks, auto-end
#   test_frames.cpp        the 433 MHz frame builders, against OpenShock's own assertions
set -e
cd "$(dirname "$0")"
mkdir -p build

g++ -std=c++17 -O1 -Wall -Wextra -o build/test_trainer_math test_trainer_math.cpp
./build/test_trainer_math

g++ -std=c++17 -O1 -Wall -Wextra -I ../../src -o build/test_trainer_menu test_trainer_menu.cpp
./build/test_trainer_menu

g++ -std=c++17 -O1 -Wall -Wextra -I ../../src -o build/test_trainer_session test_trainer_session.cpp
./build/test_trainer_session

g++ -std=c++17 -O1 -Wall -Wextra -I ../../src -o build/test_trainer_director test_trainer_director.cpp
./build/test_trainer_director

g++ -std=c++17 -O1 -Wall -Wextra -I ../../src -o build/test_calibration test_calibration.cpp
./build/test_calibration

g++ -std=c++17 -O1 -Wall -Wextra -I ../../src -o build/test_trainer_screen test_trainer_screen.cpp
./build/test_trainer_screen

g++ -std=c++17 -O1 -Wall -Wextra -I ../../src -o build/test_crop test_crop.cpp
./build/test_crop

g++ -std=c++17 -O1 -Wall -Wextra -I ../../src -o build/test_trainer_commands test_trainer_commands.cpp
./build/test_trainer_commands

g++ -std=c++17 -O1 -Wall -Wextra -I ../../src -o build/test_consequence test_consequence.cpp
./build/test_consequence

# The firmware's JSON maps and the shared schema must agree.
python3 ../../scripts/check-contract.py

g++ -std=c++17 -O1 -Wall -Wextra -I ../../src -o build/test_frames test_frames.cpp
./build/test_frames

g++ -std=c++17 -O1 -Wall -Wextra -o build/test_party_replay test_party_replay.cpp
./build/test_party_replay

g++ -std=c++17 -O1 -Wall -Wextra -I ../../src -o build/test_party_protocol test_party_protocol.cpp
./build/test_party_protocol

g++ -std=c++17 -O1 -Wall -Wextra -o build/test_flash_safety test_flash_safety.cpp
./build/test_flash_safety

# The browser's helpers (Node 24 runs the TypeScript directly).
node --test stopShocks.test.mjs deletePreset.test.mjs firmwareUpdate.test.mjs

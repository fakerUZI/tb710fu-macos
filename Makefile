BUILD_DIR := .build
CPPFLAGS += -Wall -Wextra -Werror
CXXFLAGS += -O2 -std=c++17
CFLAGS += -O2 -std=c11
BT_DIR := components/bluetooth
BT_SOURCES := $(BT_DIR)/Tb710fuBluetoothHci.c $(BT_DIR)/Tb710fuBluetoothSerial.c
BT_HEADERS := $(BT_SOURCES:.c=.h)

.PHONY: test test-portable test-camera

test: test-portable test-camera

test-portable: $(BUILD_DIR)/test-ucsi $(BUILD_DIR)/test-lpi $(BUILD_DIR)/test-bluetooth
	$(BUILD_DIR)/test-ucsi
	$(BUILD_DIR)/test-lpi
	$(BUILD_DIR)/test-bluetooth

test-camera: $(BUILD_DIR)/test-camera
	$(BUILD_DIR)/test-camera

$(BUILD_DIR):
	mkdir -p $@

$(BUILD_DIR)/test-ucsi: tests/ucsi_test.cpp components/ucsi/QcomUcsi.h | $(BUILD_DIR)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -Icomponents/ucsi $< -o $@

$(BUILD_DIR)/test-lpi: tests/armcpu_lpi_test.cpp patches/armcpu/ArmGicLpi.h | $(BUILD_DIR)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -pthread $< -o $@

$(BUILD_DIR)/test-camera: tests/rear_camera_test.c components/rear-camera/RearCameraFrame.c components/rear-camera/RearCameraFrame.h | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -Icomponents/rear-camera tests/rear_camera_test.c components/rear-camera/RearCameraFrame.c \
		-framework CoreMedia -framework CoreVideo -framework CoreFoundation -o $@

$(BUILD_DIR)/test-bluetooth: tests/bluetooth_serial_test.c $(BT_SOURCES) $(BT_HEADERS) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -I$(BT_DIR) $< $(BT_SOURCES) -o $@

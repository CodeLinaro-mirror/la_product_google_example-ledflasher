# Copyright 2015 The Android Open Source Project
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#      http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.

LOCAL_PATH := $(call my-dir)

include $(CLEAR_VARS)
LOCAL_MODULE := ledservice
LOCAL_CPP_EXTENSION := .cc
LOCAL_REQUIRED_MODULES := init.ledservice.rc

LOCAL_SRC_FILES := \
	dbus_bindings/dbus-service-config.json \
	dbus_bindings/com.android.LEDService.Service.dbus-xml \
	dbus_service.cc \
	ledservice.cc \
	ledstatus.cc \

LOCAL_SHARED_LIBRARIES := \
	libchrome \
	libchrome-dbus \
	libchromeos \
	libchromeos-dbus \
	libchromeos-stream \
	libdbus \

LOCAL_C_INCLUDES := external/gtest/include
LOCAL_CFLAGS := -Wall -Werror -Wno-sign-promo
LOCAL_RTTI_FLAG := -frtti

include $(BUILD_EXECUTABLE)

include $(CLEAR_VARS)
LOCAL_MODULE := libledservice-client
LOCAL_DBUS_PROXY_PREFIX := ledservice

LOCAL_SRC_FILES := \
	dbus_bindings/dbus-service-config.json \
	dbus_bindings/com.android.LEDService.Service.dbus-xml \

include $(BUILD_SHARED_LIBRARY)

include $(CLEAR_VARS)
LOCAL_MODULE := init.ledservice.rc
LOCAL_MODULE_CLASS := ETC
LOCAL_MODULE_PATH := $(PRODUCT_OUT)/$(TARGET_COPY_OUT_INITRCD)
LOCAL_SRC_FILES := $(LOCAL_MODULE)

include $(BUILD_PREBUILT)

include $(CLEAR_VARS)
LOCAL_MODULE := com.android.LEDService.conf
LOCAL_MODULE_CLASS := ETC
LOCAL_MODULE_PATH := $(TARGET_OUT_ETC)/dbus-1
LOCAL_SRC_FILES := etc/dbus-1/com.android.LEDService.conf
include $(BUILD_PREBUILT)

#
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
#

$(call inherit-product, device/generic/brillo/brillo_base.mk)

PRODUCT_NAME := ledflasher
PRODUCT_BRAND := Brillo

PRODUCT_DEVICE := dragonboard

PRODUCT_PACKAGES += \
  ledflasher \
  ledservice \

# Install LED Flasher config file for weaved.
PRODUCT_COPY_FILES += \
  $(LOCAL_PATH)/weaved.conf:system/etc/weaved/weaved.conf

BOARD_SEPOLICY_DIRS := $(BOARD_SEPOLICY_DIRS) $(LOCAL_PATH)/sepolicy

# Adds some product specific properties.
# * ro.product.build_target_id is the id of this project, used by the backends
#   to route metrics/crash reports to the right customer.
PRODUCT_PROPERTY_OVERRIDES += \
  ro.product.product_id=developer-boards:brillo-starter-board-qualcomm \
  crash_reporter.server=https://clients2.google.com/bc/report \

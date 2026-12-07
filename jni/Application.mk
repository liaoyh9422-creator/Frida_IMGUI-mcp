APP_ABI      := arm64-v8a
APP_PLATFORM := android-24
APP_STL      := c++_static
APP_OPTIM    := release

APP_CFLAGS   += -Oz -ffunction-sections -fdata-sections -fvisibility=hidden
APP_CPPFLAGS += -Oz -ffunction-sections -fdata-sections -fvisibility=hidden -std=c++17
APP_LDFLAGS  += -Wl,--gc-sections

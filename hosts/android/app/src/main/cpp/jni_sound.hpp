#pragma once

// JNI descriptor for QuendorEngine.onSound(number, effect, volume, repeats,
// channel, format, data). Six ints and a byte array. A shorter descriptor
// fails GetMethodID and must leave sound unavailable.
inline constexpr const char* kQuendorOnSoundSignature = "(IIIIII[B)V";

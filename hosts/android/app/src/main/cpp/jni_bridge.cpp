#include "android_host.hpp"
#include "jni_sound.hpp"
#include "utf16_utf8.hpp"

#include "quendor/aiff.hpp"
#include "quendor/unicode.hpp"
#include "quendor/version.hpp"
#include "quendor/vm.hpp"

#include <android/log.h>
#include <jni.h>

#include <cstdint>
#include <exception>
#include <memory>
#include <string>
#include <vector>

namespace {

struct Engine {
  quendor::AndroidHost host;
  quendor::Vm vm;
  JNIEnv* env = nullptr;
  jobject self = nullptr;
  jmethodID save_mid = nullptr;
  jmethodID restore_mid = nullptr;
  jmethodID key_mid = nullptr;
  jmethodID line_mid = nullptr;
  jmethodID line_text_mid = nullptr;
  jmethodID line_term_mid = nullptr;
  jmethodID sound_mid = nullptr;

  Engine() : vm(host) {
    host.save_fn = [this](const std::vector<std::uint8_t>& data) { return call_save(data); };
    host.restore_fn = [this](std::vector<std::uint8_t>& out) { return call_restore(out); };
    host.key_fn = [this](std::uint16_t& zscii, int timeout_tenths) {
      return call_key(zscii, timeout_tenths);
    };
    host.line_fn = [this](std::string& out, std::uint16_t& terminator, int timeout_tenths) {
      return call_line(out, terminator, timeout_tenths);
    };
    host.sound_fn = [this](const quendor::HostPort::SoundCommand& command) { call_sound(command); };
  }

  void cache_methods(JNIEnv* jni, jobject thiz) {
    if (save_mid != nullptr && restore_mid != nullptr && sound_mid != nullptr) {
      return;
    }
    jclass cls = jni->GetObjectClass(thiz);
    if (cls == nullptr) {
      return;
    }
    if (save_mid == nullptr) {
      save_mid = jni->GetMethodID(cls, "onSaveQuetzal", "([B)Z");
      if (save_mid == nullptr) {
        jni->ExceptionClear();
      }
    }
    if (restore_mid == nullptr) {
      restore_mid = jni->GetMethodID(cls, "onRestoreQuetzal", "()[B");
      if (restore_mid == nullptr) {
        jni->ExceptionClear();
      }
    }
    if (key_mid == nullptr) {
      key_mid = jni->GetMethodID(cls, "onAwaitKey", "(I)I");
      if (key_mid == nullptr) {
        jni->ExceptionClear();
      }
    }
    if (line_mid == nullptr) {
      line_mid = jni->GetMethodID(cls, "onAwaitLine", "(I)I");
      if (line_mid == nullptr) {
        jni->ExceptionClear();
      }
    }
    if (line_text_mid == nullptr) {
      line_text_mid = jni->GetMethodID(cls, "onAwaitLineText", "()Ljava/lang/String;");
      if (line_text_mid == nullptr) {
        jni->ExceptionClear();
      }
    }
    if (line_term_mid == nullptr) {
      line_term_mid = jni->GetMethodID(cls, "onAwaitLineTerminator", "()I");
      if (line_term_mid == nullptr) {
        jni->ExceptionClear();
      }
    }
    if (sound_mid == nullptr) {
      sound_mid = jni->GetMethodID(cls, "onSound", kQuendorOnSoundSignature);
      if (sound_mid == nullptr) {
        jni->ExceptionClear();
        __android_log_print(ANDROID_LOG_ERROR, "quendor",
                            "onSound%s is missing; sound stays unavailable",
                            kQuendorOnSoundSignature);
      }
    }
    host.sound_ready = sound_mid != nullptr;
    jni->DeleteLocalRef(cls);
  }

  void call_sound(const quendor::HostPort::SoundCommand& command) {
    if (env == nullptr || self == nullptr || sound_mid == nullptr) {
      return;
    }
    jbyteArray arr = nullptr;
    if (command.data != nullptr && command.size > 0 &&
        command.size <= static_cast<std::size_t>(INT32_MAX)) {
      arr = env->NewByteArray(static_cast<jsize>(command.size));
      if (arr != nullptr) {
        env->SetByteArrayRegion(arr, 0, static_cast<jsize>(command.size),
                                reinterpret_cast<const jbyte*>(command.data));
      } else {
        env->ExceptionClear();
      }
    }
    env->CallVoidMethod(self, sound_mid, static_cast<jint>(command.number),
                        static_cast<jint>(command.effect), static_cast<jint>(command.volume),
                        static_cast<jint>(command.repeats), static_cast<jint>(command.channel),
                        static_cast<jint>(command.format), arr);
    if (env->ExceptionCheck()) {
      env->ExceptionClear();
    }
    if (arr != nullptr) {
      env->DeleteLocalRef(arr);
    }
  }

  bool call_save(const std::vector<std::uint8_t>& data) {
    if (env == nullptr || self == nullptr || save_mid == nullptr) {
      return false;
    }
    const jmethodID mid = save_mid;
    if (data.size() > static_cast<std::size_t>(INT32_MAX)) {
      return false;
    }
    jbyteArray arr = env->NewByteArray(static_cast<jsize>(data.size()));
    if (arr == nullptr) {
      env->ExceptionClear();
      return false;
    }
    if (!data.empty()) {
      env->SetByteArrayRegion(arr, 0, static_cast<jsize>(data.size()),
                              reinterpret_cast<const jbyte*>(data.data()));
    }
    const jboolean ok = env->CallBooleanMethod(self, mid, arr);
    if (env->ExceptionCheck()) {
      env->ExceptionClear();
      return false;
    }
    return ok == JNI_TRUE;
  }

  bool call_restore(std::vector<std::uint8_t>& out) {
    out.clear();
    if (env == nullptr || self == nullptr || restore_mid == nullptr) {
      return false;
    }
    const jmethodID mid = restore_mid;
    jobject result = env->CallObjectMethod(self, mid);
    if (env->ExceptionCheck()) {
      env->ExceptionClear();
      return false;
    }
    if (result == nullptr) {
      return false;
    }
    auto* arr = static_cast<jbyteArray>(result);
    const jsize n = env->GetArrayLength(arr);
    if (n < 0) {
      return false;
    }
    out.resize(static_cast<std::size_t>(n));
    if (n > 0) {
      env->GetByteArrayRegion(arr, 0, n, reinterpret_cast<jbyte*>(out.data()));
    }
    return true;
  }

  int call_key(std::uint16_t& zscii, int timeout_tenths) {
    zscii = 0;
    if (env == nullptr || self == nullptr || key_mid == nullptr) {
      return 0;
    }
    const jint code = env->CallIntMethod(self, key_mid, static_cast<jint>(timeout_tenths));
    if (env->ExceptionCheck()) {
      env->ExceptionClear();
      return 0;
    }
    if (code < 0) {
      return -1;
    }
    if (code == 0) {
      return 0;
    }
    zscii = static_cast<std::uint16_t>(code);
    return 1;
  }

  int call_line(std::string& out, std::uint16_t& terminator, int timeout_tenths) {
    out.clear();
    terminator = quendor::kZsciiNewline;
    if (env == nullptr || self == nullptr || line_mid == nullptr) {
      return 0;
    }
    const jint status = env->CallIntMethod(self, line_mid, static_cast<jint>(timeout_tenths));
    if (env->ExceptionCheck()) {
      env->ExceptionClear();
      return 0;
    }
    if (status < 0) {
      return -1;
    }
    if (status == 0 || line_text_mid == nullptr) {
      return 0;
    }
    jobject result = env->CallObjectMethod(self, line_text_mid);
    if (env->ExceptionCheck()) {
      env->ExceptionClear();
      return 0;
    }
    if (result == nullptr) {
      return 0;
    }
    auto* text = static_cast<jstring>(result);
    const char* chars = env->GetStringUTFChars(text, nullptr);
    if (chars == nullptr) {
      return 0;
    }
    out = chars;
    env->ReleaseStringUTFChars(text, chars);
    if (line_term_mid != nullptr) {
      const jint term = env->CallIntMethod(self, line_term_mid);
      if (env->ExceptionCheck()) {
        env->ExceptionClear();
      } else if (term > 0) {
        terminator = static_cast<std::uint16_t>(term & 0xFFFF);
      }
    }
    return 1;
  }
};

Engine* engine_of(jlong handle) { return reinterpret_cast<Engine*>(handle); }

jstring utf(JNIEnv* env, const std::string& s) { return env->NewStringUTF(s.c_str()); }

}  // namespace

extern "C" JNIEXPORT jstring JNICALL
Java_org_quendor_app_QuendorEngine_nativeVersion(JNIEnv* env, jclass) {
  return env->NewStringUTF(quendor::version());
}

extern "C" JNIEXPORT jboolean JNICALL
Java_org_quendor_app_QuendorEngine_nativeStoryVersionAccepted(JNIEnv*, jclass, jint version) {
  return quendor::story_version_accepted(version) ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT jlong JNICALL
Java_org_quendor_app_QuendorEngine_nativeCreate(JNIEnv* env, jobject self) {
  try {
    auto* engine = new Engine();
    engine->cache_methods(env, self);
    return reinterpret_cast<jlong>(engine);
  } catch (const std::exception&) {
    return 0;
  }
}

extern "C" JNIEXPORT void JNICALL
Java_org_quendor_app_QuendorEngine_nativeDestroy(JNIEnv*, jobject, jlong handle) {
  delete engine_of(handle);
}

namespace {

std::vector<quendor::Byte> bytes_of(JNIEnv* env, jbyteArray arr) {
  if (arr == nullptr) {
    return {};
  }
  const jsize n = env->GetArrayLength(arr);
  std::vector<quendor::Byte> bytes(static_cast<std::size_t>(n > 0 ? n : 0));
  if (n > 0) {
    env->GetByteArrayRegion(arr, 0, n, reinterpret_cast<jbyte*>(bytes.data()));
  }
  return bytes;
}

jstring load_result(JNIEnv* env, bool ok, std::string err) {
  if (!ok) {
    if (err.empty()) {
      err = "load failed";
    }
    return utf(env, err);
  }
  return nullptr;
}

}  // namespace

extern "C" JNIEXPORT jstring JNICALL
Java_org_quendor_app_QuendorEngine_nativeLoad(JNIEnv* env, jobject, jlong handle,
                                              jbyteArray story) {
  Engine* engine = engine_of(handle);
  if (engine == nullptr || story == nullptr) {
    return utf(env, "no story");
  }
  std::string err;
  bool ok = false;
  try {
    ok = engine->vm.load(bytes_of(env, story), &err);
  } catch (const std::exception& ex) {
    err = ex.what();
    ok = false;
  }
  return load_result(env, ok, err);
}

extern "C" JNIEXPORT jstring JNICALL
Java_org_quendor_app_QuendorEngine_nativeLoadWithBlorb(JNIEnv* env, jobject, jlong handle,
                                                       jbyteArray story, jbyteArray blorb) {
  Engine* engine = engine_of(handle);
  if (engine == nullptr || story == nullptr || blorb == nullptr) {
    return utf(env, "no story");
  }
  std::string err;
  bool ok = false;
  try {
    ok = engine->vm.load_with_blorb(bytes_of(env, story), bytes_of(env, blorb), &err);
  } catch (const std::exception& ex) {
    err = ex.what();
    ok = false;
  }
  return load_result(env, ok, err);
}

extern "C" JNIEXPORT void JNICALL
Java_org_quendor_app_QuendorEngine_nativeSoundFinished(JNIEnv* env, jobject self, jlong handle,
                                                       jint channel) {
  Engine* engine = engine_of(handle);
  if (engine == nullptr) {
    return;
  }
  engine->cache_methods(env, self);
  engine->env = env;
  engine->self = self;
  try {
    const auto ch = channel == 1 ? quendor::HostPort::SoundChannel::Music
                                 : quendor::HostPort::SoundChannel::Sample;
    engine->vm.sound_finished(ch);
  } catch (const std::exception&) {
  }
  engine->env = nullptr;
  engine->self = nullptr;
}

extern "C" JNIEXPORT jbyteArray JNICALL
Java_org_quendor_app_QuendorEngine_nativeDecodeAiff(JNIEnv* env, jclass, jbyteArray payload) {
  if (payload == nullptr) {
    return nullptr;
  }
  const auto bytes = bytes_of(env, payload);
  const auto pcm = quendor::decode_aiff(bytes.data(), bytes.size());
  if (!pcm.ok) {
    return nullptr;
  }
  // rate, channels, then little-endian PCM16 samples.
  const std::size_t nbytes = 8 + pcm.samples.size() * 2;
  if (nbytes > static_cast<std::size_t>(INT32_MAX)) {
    return nullptr;
  }
  jbyteArray arr = env->NewByteArray(static_cast<jsize>(nbytes));
  if (arr == nullptr) {
    env->ExceptionClear();
    return nullptr;
  }
  std::vector<jbyte> out(nbytes);
  const auto rate = static_cast<std::uint32_t>(pcm.sample_rate);
  out[0] = static_cast<jbyte>(rate & 0xFF);
  out[1] = static_cast<jbyte>((rate >> 8) & 0xFF);
  out[2] = static_cast<jbyte>((rate >> 16) & 0xFF);
  out[3] = static_cast<jbyte>((rate >> 24) & 0xFF);
  out[4] = static_cast<jbyte>(pcm.channels & 0xFF);
  out[5] = 0;
  out[6] = 0;
  out[7] = 0;
  for (std::size_t i = 0; i < pcm.samples.size(); ++i) {
    const auto s = static_cast<std::uint16_t>(pcm.samples[i]);
    out[8 + i * 2] = static_cast<jbyte>(s & 0xFF);
    out[8 + i * 2 + 1] = static_cast<jbyte>((s >> 8) & 0xFF);
  }
  env->SetByteArrayRegion(arr, 0, static_cast<jsize>(nbytes), out.data());
  return arr;
}

extern "C" JNIEXPORT jint JNICALL
Java_org_quendor_app_QuendorEngine_nativeRun(JNIEnv* env, jobject self, jlong handle) {
  Engine* engine = engine_of(handle);
  if (engine == nullptr) {
    return static_cast<jint>(quendor::RunState::StoppedError);
  }
  engine->cache_methods(env, self);
  engine->env = env;
  engine->self = self;
  quendor::RunState state = quendor::RunState::StoppedError;
  try {
    state = engine->vm.run();
  } catch (const std::exception&) {
    state = quendor::RunState::StoppedError;
  }
  engine->env = nullptr;
  engine->self = nullptr;
  return static_cast<jint>(state);
}

extern "C" JNIEXPORT jboolean JNICALL
Java_org_quendor_app_QuendorEngine_nativeProvideInput(JNIEnv* env, jobject self, jlong handle,
                                                      jstring line) {
  Engine* engine = engine_of(handle);
  if (engine == nullptr || line == nullptr) {
    return JNI_FALSE;
  }
  const jsize nchars = env->GetStringLength(line);
  const jchar* chars = env->GetStringChars(line, nullptr);
  if (chars == nullptr) {
    return JNI_FALSE;
  }
  const std::string text =
      quendor::utf16_to_utf8(reinterpret_cast<const std::uint16_t*>(chars),
                             static_cast<std::size_t>(nchars < 0 ? 0 : nchars));
  env->ReleaseStringChars(line, chars);
  engine->cache_methods(env, self);
  engine->env = env;
  engine->self = self;
  bool ok = false;
  try {
    ok = engine->vm.provide_input(text);
  } catch (const std::exception&) {
    ok = false;
  }
  engine->env = nullptr;
  engine->self = nullptr;
  return ok ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_org_quendor_app_QuendorEngine_nativeProvideInputTerminated(JNIEnv* env, jobject self,
                                                                jlong handle, jstring line,
                                                                jint terminator) {
  Engine* engine = engine_of(handle);
  if (engine == nullptr || line == nullptr) {
    return JNI_FALSE;
  }
  const jsize nchars = env->GetStringLength(line);
  const jchar* chars = env->GetStringChars(line, nullptr);
  if (chars == nullptr) {
    return JNI_FALSE;
  }
  const std::string text =
      quendor::utf16_to_utf8(reinterpret_cast<const std::uint16_t*>(chars),
                             static_cast<std::size_t>(nchars < 0 ? 0 : nchars));
  env->ReleaseStringChars(line, chars);
  engine->cache_methods(env, self);
  engine->env = env;
  engine->self = self;
  bool ok = false;
  try {
    ok = engine->vm.provide_input_terminated(text, static_cast<quendor::Word>(terminator & 0xFFFF));
  } catch (const std::exception&) {
    ok = false;
  }
  engine->env = nullptr;
  engine->self = nullptr;
  return ok ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT jintArray JNICALL
Java_org_quendor_app_QuendorEngine_nativeTerminators(JNIEnv* env, jobject, jlong handle) {
  Engine* engine = engine_of(handle);
  if (engine == nullptr) {
    return nullptr;
  }
  const std::vector<int> codes = quendor::expanded_terminator_codes(engine->vm.memory());
  jintArray arr = env->NewIntArray(static_cast<jsize>(codes.size()));
  if (arr == nullptr) {
    env->ExceptionClear();
    return nullptr;
  }
  if (!codes.empty()) {
    std::vector<jint> copy(codes.begin(), codes.end());
    env->SetIntArrayRegion(arr, 0, static_cast<jsize>(copy.size()), copy.data());
  }
  return arr;
}

extern "C" JNIEXPORT jstring JNICALL
Java_org_quendor_app_QuendorEngine_nativeTakePrefill(JNIEnv* env, jobject, jlong handle) {
  Engine* engine = engine_of(handle);
  if (engine == nullptr) {
    return utf(env, "");
  }
  return utf(env, engine->host.take_prefill());
}

extern "C" JNIEXPORT jstring JNICALL
Java_org_quendor_app_QuendorEngine_nativeTakeText(JNIEnv* env, jobject, jlong handle) {
  Engine* engine = engine_of(handle);
  if (engine == nullptr) {
    return utf(env, "");
  }
  return utf(env, engine->host.take_text());
}

extern "C" JNIEXPORT jstring JNICALL
Java_org_quendor_app_QuendorEngine_nativeStatusLeft(JNIEnv* env, jobject, jlong handle) {
  Engine* engine = engine_of(handle);
  if (engine == nullptr) {
    return utf(env, "");
  }
  return utf(env, engine->host.status_left());
}

extern "C" JNIEXPORT jstring JNICALL
Java_org_quendor_app_QuendorEngine_nativeStatusRight(JNIEnv* env, jobject, jlong handle) {
  Engine* engine = engine_of(handle);
  if (engine == nullptr) {
    return utf(env, "");
  }
  return utf(env, engine->host.status_right());
}

extern "C" JNIEXPORT jstring JNICALL
Java_org_quendor_app_QuendorEngine_nativeTakeDiagnostics(JNIEnv* env, jobject, jlong handle) {
  Engine* engine = engine_of(handle);
  if (engine == nullptr) {
    return utf(env, "");
  }
  return utf(env, engine->host.take_diagnostics());
}

extern "C" JNIEXPORT jstring JNICALL
Java_org_quendor_app_QuendorEngine_nativeLastError(JNIEnv* env, jobject, jlong handle) {
  Engine* engine = engine_of(handle);
  if (engine == nullptr) {
    return utf(env, "");
  }
  const std::string fatal = engine->host.fatal_message();
  if (!fatal.empty()) {
    return utf(env, fatal);
  }
  return utf(env, engine->vm.last_error());
}

extern "C" JNIEXPORT jint JNICALL
Java_org_quendor_app_QuendorEngine_nativeState(JNIEnv*, jobject, jlong handle) {
  Engine* engine = engine_of(handle);
  if (engine == nullptr) {
    return static_cast<jint>(quendor::RunState::StoppedError);
  }
  return static_cast<jint>(engine->vm.state());
}

extern "C" JNIEXPORT void JNICALL
Java_org_quendor_app_QuendorEngine_nativeSetDisplayCaps(JNIEnv*, jobject, jlong handle,
                                                       jboolean status_line, jboolean screen_split,
                                                       jboolean variable_pitch) {
  Engine* engine = engine_of(handle);
  if (engine == nullptr) {
    return;
  }
  quendor::Vm::DisplayCaps caps;
  caps.status_line = status_line == JNI_TRUE;
  caps.screen_split = screen_split == JNI_TRUE;
  caps.variable_pitch = variable_pitch == JNI_TRUE;
  engine->vm.set_display_caps(caps);
}

extern "C" JNIEXPORT jboolean JNICALL
Java_org_quendor_app_QuendorEngine_nativeFixedPitch(JNIEnv*, jobject, jlong handle) {
  Engine* engine = engine_of(handle);
  if (engine == nullptr) {
    return JNI_FALSE;
  }
  return engine->vm.fixed_pitch() ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT jbyteArray JNICALL
Java_org_quendor_app_QuendorEngine_nativeExportSession(JNIEnv* env, jobject, jlong handle) {
  Engine* engine = engine_of(handle);
  if (engine == nullptr) {
    return nullptr;
  }
  std::vector<std::uint8_t> blob;
  std::string err;
  try {
    if (!engine->vm.export_session(blob, &err) || blob.empty()) {
      return nullptr;
    }
  } catch (const std::exception&) {
    return nullptr;
  }
  if (blob.size() > static_cast<std::size_t>(INT32_MAX)) {
    return nullptr;
  }
  jbyteArray arr = env->NewByteArray(static_cast<jsize>(blob.size()));
  if (arr == nullptr) {
    env->ExceptionClear();
    return nullptr;
  }
  env->SetByteArrayRegion(arr, 0, static_cast<jsize>(blob.size()),
                          reinterpret_cast<const jbyte*>(blob.data()));
  return arr;
}

extern "C" JNIEXPORT jstring JNICALL
Java_org_quendor_app_QuendorEngine_nativeImportSession(JNIEnv* env, jobject, jlong handle,
                                                      jbyteArray blob) {
  Engine* engine = engine_of(handle);
  if (engine == nullptr || blob == nullptr) {
    return utf(env, "no session");
  }
  const jsize n = env->GetArrayLength(blob);
  std::vector<std::uint8_t> bytes(static_cast<std::size_t>(n > 0 ? n : 0));
  if (n > 0) {
    env->GetByteArrayRegion(blob, 0, n, reinterpret_cast<jbyte*>(bytes.data()));
  }
  std::string err;
  bool ok = false;
  try {
    ok = engine->vm.import_session(bytes, &err);
  } catch (const std::exception& ex) {
    err = ex.what();
    ok = false;
  }
  if (!ok) {
    if (err.empty()) {
      err = "session restore failed";
    }
    return utf(env, err);
  }
  return nullptr;
}

extern "C" JNIEXPORT void JNICALL
Java_org_quendor_app_QuendorEngine_nativeConfigureV4(JNIEnv*, jobject, jlong handle, jint lines,
                                                    jint cols) {
  Engine* engine = engine_of(handle);
  if (engine == nullptr) {
    return;
  }
  int height = lines < 1 ? 24 : lines;
  int width = cols < 1 ? 40 : cols;
  if (height > 254) {
    height = 254;
  }
  if (width > 255) {
    width = 255;
  }
  engine->host.set_grid_columns(width);
  quendor::Vm::V4Header hdr = engine->vm.v4_header();
  hdr.screen_height_lines = static_cast<quendor::Byte>(height);
  hdr.screen_width_chars = static_cast<quendor::Byte>(width);
  hdr.bold = true;
  hdr.italic = true;
  hdr.fixed_pitch = true;
  hdr.timed_input = true;
  if (static_cast<int>(engine->vm.header().version) >= 5) {
    hdr.colours = true;
  }
  engine->vm.set_v4_header(hdr);
}

extern "C" JNIEXPORT jintArray JNICALL
Java_org_quendor_app_QuendorEngine_nativeTakeStyleTable(JNIEnv* env, jobject, jlong handle) {
  Engine* engine = engine_of(handle);
  if (engine == nullptr) {
    return nullptr;
  }
  const std::vector<int> table = engine->host.take_style_table();
  jintArray arr = env->NewIntArray(static_cast<jsize>(table.size()));
  if (arr == nullptr) {
    env->ExceptionClear();
    return nullptr;
  }
  if (!table.empty()) {
    std::vector<jint> copy(table.begin(), table.end());
    env->SetIntArrayRegion(arr, 0, static_cast<jsize>(copy.size()), copy.data());
  }
  return arr;
}

extern "C" JNIEXPORT jstring JNICALL
Java_org_quendor_app_QuendorEngine_nativeUpperText(JNIEnv* env, jobject, jlong handle) {
  Engine* engine = engine_of(handle);
  if (engine == nullptr) {
    return utf(env, "");
  }
  return utf(env, engine->host.upper_text());
}

extern "C" JNIEXPORT jintArray JNICALL
Java_org_quendor_app_QuendorEngine_nativeUpperStyleTable(JNIEnv* env, jobject, jlong handle) {
  Engine* engine = engine_of(handle);
  if (engine == nullptr) {
    return nullptr;
  }
  const std::vector<int> table = engine->host.upper_style_table();
  jintArray arr = env->NewIntArray(static_cast<jsize>(table.size()));
  if (arr == nullptr) {
    env->ExceptionClear();
    return nullptr;
  }
  if (!table.empty()) {
    std::vector<jint> copy(table.begin(), table.end());
    env->SetIntArrayRegion(arr, 0, static_cast<jsize>(copy.size()), copy.data());
  }
  return arr;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_org_quendor_app_QuendorEngine_nativeTakeLowerClear(JNIEnv*, jobject, jlong handle) {
  Engine* engine = engine_of(handle);
  if (engine == nullptr) {
    return JNI_FALSE;
  }
  return engine->host.take_lower_clear() ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT jint JNICALL
Java_org_quendor_app_QuendorEngine_nativeStoryVersion(JNIEnv*, jobject, jlong handle) {
  Engine* engine = engine_of(handle);
  if (engine == nullptr) {
    return 0;
  }
  return static_cast<jint>(engine->vm.header().version);
}

extern "C" JNIEXPORT jint JNICALL
Java_org_quendor_app_QuendorEngine_nativeUpperLines(JNIEnv*, jobject, jlong handle) {
  Engine* engine = engine_of(handle);
  if (engine == nullptr) {
    return 0;
  }
  return engine->host.upper_lines();
}

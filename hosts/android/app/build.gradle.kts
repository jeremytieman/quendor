import java.io.File
import java.util.Base64

plugins {
    id("com.android.application")
    id("org.jetbrains.kotlin.android")
}

val releaseSecretNames = listOf(
    "ANDROID_KEYSTORE_B64",
    "ANDROID_KEYSTORE_PASSWORD",
    "ANDROID_KEY_ALIAS",
    "ANDROID_KEY_PASSWORD",
)
val releaseSecrets = releaseSecretNames.associateWith { System.getenv(it).orEmpty() }
val releaseConfigured = releaseSecrets.values.all { it.isNotBlank() }
val releasePartial = releaseSecrets.values.any { it.isNotBlank() } && !releaseConfigured
if (releasePartial) {
    throw GradleException(
        "Release signing needs every one of ${releaseSecretNames.joinToString(", ")}, or none of them.",
    )
}
// CI sets RUNNER_TEMP. Do not drop the keystore into app/build/.
val releaseStoreDir = System.getenv("RUNNER_TEMP")?.takeIf { it.isNotBlank() }
    ?: System.getProperty("java.io.tmpdir")
val releaseStore = File(releaseStoreDir, "quendor-release.keystore")
if (releaseConfigured) {
    logger.lifecycle("Quendor signing: release keystore from the environment")
} else {
    logger.lifecycle("Quendor signing: debug keystore (release secrets are not set)")
}

android {
    namespace = "org.quendor.app"
    compileSdk = 35
    buildToolsVersion = "35.0.0"
    ndkVersion = "28.2.13676358"

    defaultConfig {
        applicationId = "org.quendor.app"
        minSdk = 26
        targetSdk = 35
        versionCode = 3
        versionName = "0.4.2"

        ndk {
            abiFilters += listOf("armeabi-v7a", "arm64-v8a")
        }

        externalNativeBuild {
            cmake {
                val quendorRoot = rootProject.projectDir.parentFile.parentFile.absolutePath
                arguments += listOf(
                    "-DQUENDOR_ROOT=$quendorRoot",
                    "-DANDROID_STL=c++_shared",
                )
                cppFlags += "-std=c++17"
            }
        }
    }

    signingConfigs {
        if (releaseConfigured) {
            create("releaseEnv") {
                releaseStore.parentFile.mkdirs()
                try {
                    releaseStore.writeBytes(Base64.getDecoder().decode(releaseSecrets["ANDROID_KEYSTORE_B64"]))
                } catch (error: IllegalArgumentException) {
                    throw GradleException("ANDROID_KEYSTORE_B64 is not valid base64", error)
                }
                storeFile = releaseStore
                storeType = "pkcs12"
                storePassword = releaseSecrets["ANDROID_KEYSTORE_PASSWORD"]
                keyAlias = releaseSecrets["ANDROID_KEY_ALIAS"]
                keyPassword = releaseSecrets["ANDROID_KEY_PASSWORD"]
            }
        }
    }

    buildTypes {
        debug {
            // The sideload MVP is assembleDebug so the APK stays debuggable.
            // When the release keystore is configured, this build type still
            // uses it. Updates then keep one signer. The debug keystore is
            // only the fallback when those secrets are absent.
            if (releaseConfigured) {
                signingConfig = signingConfigs.getByName("releaseEnv")
            }
        }
        release {
            isMinifyEnabled = false
            if (releaseConfigured) {
                signingConfig = signingConfigs.getByName("releaseEnv")
            }
        }
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }

    kotlinOptions {
        jvmTarget = "17"
    }

    externalNativeBuild {
        cmake {
            path = file("src/main/cpp/CMakeLists.txt")
            version = "3.22.1"
        }
    }

    packaging {
        jniLibs {
            useLegacyPackaging = false
        }
    }

    buildFeatures {
        viewBinding = true
    }

    testOptions {
        unitTests.isIncludeAndroidResources = true
    }
}

dependencies {
    implementation("androidx.core:core-ktx:1.15.0")
    implementation("androidx.appcompat:appcompat:1.7.0")
    implementation("androidx.activity:activity-ktx:1.9.3")
    implementation("androidx.lifecycle:lifecycle-viewmodel-ktx:2.8.7")
    implementation("androidx.lifecycle:lifecycle-runtime-ktx:2.8.7")
    // Material is the UI library. This project does not use Google Play Services.
    implementation("com.google.android.material:material:1.12.0")
    testImplementation("junit:junit:4.13.2")
    testImplementation("androidx.test:core:1.6.1")
    testImplementation("org.robolectric:robolectric:4.14.1")
}

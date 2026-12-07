plugins {
    id("com.android.application")
    id("org.jetbrains.kotlin.android")
}
android {
    namespace = "com.pitaya.nativeapp"
    compileSdk = 35
    ndkVersion = "27.2.12479018"
    defaultConfig {
        applicationId = "com.pitaya.nativeapp"
        minSdk = 26
        targetSdk = 34
        versionCode = 10
        versionName = "0.1.9-dev"
        val commit = providers.environmentVariable("GITHUB_SHA").orElse("unknown").get().let { if(it.matches(Regex("[0-9a-fA-F]{40}"))) it else "unknown" }
        buildConfigField("String","ENGINE_COMMIT","\"$commit\"")
        ndk { abiFilters += (providers.gradleProperty("pitayaAbi").orElse("arm64-v8a").get()) }
        testInstrumentationRunner = "androidx.test.runner.AndroidJUnitRunner"
        if (providers.gradleProperty("pitayaSdkGuest").orNull == "true") testInstrumentationRunnerArguments["pitayaSdkGuest"] = "true"
        externalNativeBuild { cmake { arguments += "-DANDROID_STL=c++_shared"; targets += listOf("pitaya_android","pitaya_engine","pitaya_guest_fixture","pitaya_guest_import"); if (providers.gradleProperty("pitayaSdkGuest").orNull == "true") targets += "pitaya_guest_sdk" } }
    }
    buildFeatures { prefab = true; buildConfig = true }
    externalNativeBuild { cmake { path = file("../../CMakeLists.txt"); version = "3.22.1" } }
    compileOptions { sourceCompatibility = JavaVersion.VERSION_17; targetCompatibility = JavaVersion.VERSION_17 }
    kotlinOptions { jvmTarget = "17" }
}
dependencies {
    implementation("org.apache.commons:commons-compress:1.28.0")
    implementation("org.tukaani:xz:1.10")
    implementation("androidx.games:games-activity:3.0.2")
    implementation("androidx.appcompat:appcompat:1.7.0")
    implementation("androidx.core:core-ktx:1.13.1")
    androidTestImplementation("androidx.test:runner:1.6.2")
    androidTestImplementation("androidx.test:core:1.6.1")
    androidTestImplementation("androidx.test.ext:junit:1.2.1")
}

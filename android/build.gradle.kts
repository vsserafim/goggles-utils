// No library in the APK besides Kotlin's: the screen is made of Android's own Views, and only the JVM tests ask for
// JUnit. AGP 9 compiles Kotlin by itself; the classpath line only pins its version.
buildscript {
    dependencies {
        classpath("org.jetbrains.kotlin:kotlin-gradle-plugin:2.4.0")
    }
}

plugins {
    id("com.android.application") version "9.2.1"
}

// There is a single version for Windows and Android, in the VERSION file at the root of the repository.
val versao = file("../VERSION").readText().trim()

android {
    namespace = "br.eti.serafim.gogglesutils"
    // Pinned to platform 36 and build tools 36.0.0, the ones the README asks for.
    compileSdk = 36
    buildToolsVersion = "36.0.0"

    defaultConfig {
        applicationId = "br.eti.serafim.gogglesutils"
        // 29 is the first with MediaStore.Downloads, which asks for no storage permission.
        minSdk = 29
        targetSdk = 36
        versionCode = versao.split(".").fold(0) { soma, parte -> soma * 100 + parte.toInt() }
        versionName = versao
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }

    // The simulated goggles of LiveView are for the JVM tests and the debug build, and never for the release one.
    sourceSets {
        getByName("test").kotlin.directories.add("src/simulator/kotlin")
        getByName("debug").kotlin.directories.add("src/simulator/kotlin")
    }

    // The test video is already H.264: compressing it in the APK would only cost time when opening it.
    // The languages are the same as in res/xml/locales_config.xml: a new one goes into both.
    androidResources {
        noCompress += "h264"
        localeFilters += listOf("en", "pt", "es", "fr", "it", "pl", "de")
    }

    dependenciesInfo {
        includeInApk = false
        includeInBundle = false
    }
}

/**
 * The licenses that go in the APK, for their screen: the project's own and the notices, from the root of the
 * repository, and those of the Kotlin library and of org.jetbrains:annotations, in licenses/, which are
 * license/LICENSE.txt and license/third_party/threetenbp_license.txt from JetBrains/kotlin, at tag v2.4.0.
 */
abstract class JuntarLicencas : DefaultTask() {
    @get:InputFiles
    @get:PathSensitive(PathSensitivity.NAME_ONLY)
    abstract val textos: ConfigurableFileCollection

    @get:OutputDirectory
    abstract val saida: DirectoryProperty

    @get:Inject
    abstract val arquivos: FileSystemOperations

    @TaskAction
    fun juntar() {
        textos.forEach { check(it.isFile) { "$it is missing, and the APK must carry it" } }
        arquivos.sync {
            from(textos)
            into(saida.dir("licenses"))
        }
    }
}

androidComponents {
    onVariants { variante ->
        val juntar = tasks.register<JuntarLicencas>("juntarLicencas" + variante.name.replaceFirstChar(Char::uppercase)) {
            textos.from("../LICENSE", "../THIRD_PARTY_NOTICES.md", fileTree("licenses"))
        }
        variante.sources.assets?.addGeneratedSourceDirectory(juntar, JuntarLicencas::saida)
    }
}

kotlin {
    compilerOptions {
        jvmTarget.set(org.jetbrains.kotlin.gradle.dsl.JvmTarget.JVM_17)
    }
}

dependencies {
    testImplementation("junit:junit:4.13.2")
}

// TranslationsTest reads the strings and this file from disk: without this, Gradle would not run the tests again when
// only one of them changed.
tasks.withType<Test>().configureEach {
    inputs.file("build.gradle.kts").withPropertyName("build").withPathSensitivity(PathSensitivity.RELATIVE)
    inputs.dir("src/main/res").withPropertyName("textos").withPathSensitivity(PathSensitivity.RELATIVE)
}

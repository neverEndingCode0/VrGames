#!/usr/bin/env bash
set -euo pipefail

project_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
project_file="$project_root/ChildlikeFun.uproject"
engine_root="${CHILDLIKE_UE_ROOT:-/Volumes/Data2/EpicGames/Users/Shared/Epic Games/UE_5.8}"
engine="$engine_root/Engine"
local_user="$project_root/Saved/UnrealHost"
shader_dir="$project_root/Intermediate/Shaders/tmp/"
tools_dir="$project_root/.tools"
pico="${CHILDLIKE_PICO_CLI:-$tools_dir/pico/node_modules/.bin/pico-cli}"
default_sdk="$HOME/Library/Android/sdk"
if [[ -x "$tools_dir/android-sdk/platform-tools/adb" ]]; then
    default_sdk="$tools_dir/android-sdk"
fi
android_sdk="${ANDROID_HOME:-${ANDROID_SDK_ROOT:-$default_sdk}}"
android_ndk="${NDKROOT:-${NDK_ROOT:-$android_sdk/ndk/27.2.12479018}}"
default_java="/Applications/Android Studio.app/Contents/jbr/Contents/Home"
if [[ -x "$tools_dir/jdk-21/Contents/Home/bin/java" ]]; then
    default_java="$tools_dir/jdk-21/Contents/Home"
fi
java_dir="${JAVA_HOME:-$default_java}"
package="com.childlikefun.workshop"
apk_path="$project_root/Saved/PICO/Android_ASTC/ChildlikeFun-arm64.apk"

fail() { printf '%s\n' "$*" >&2; exit 1; }

need_pico() {
    if [[ ! -x "$pico" ]]; then
        pico="$(command -v pico-cli || true)"
    fi
    [[ -n "$pico" ]] || fail "PICO CLI is missing. Run Scripts/workshop.sh install-pico."
}

run_pico() {
    env "ANDROID_HOME=$android_sdk" "ANDROID_SDK_ROOT=$android_sdk" "JAVA_HOME=$java_dir" "$pico" "$@"
}

unreal_local() {
    mkdir -p "$local_user/Library/Application Support" "$local_user/Library/Caches" \
        "$local_user/Documents" "$local_user/tmp" "$shader_dir" "$project_root/DerivedDataCache" \
        "$project_root/Saved/UBA"
    env "CFFIXED_USER_HOME=$local_user" "DOTNET_CLI_HOME=$local_user" \
        "TMPDIR=$local_user/tmp" "GRADLE_USER_HOME=$local_user/Gradle" \
        "UE-LocalDataCachePath=$project_root/DerivedDataCache" "UE-SharedDataCachePath=None" "$@"
}

engine_build() {
    [[ -f "$engine/Build/Build.version" ]] || fail "Set CHILDLIKE_UE_ROOT to your UE 5.8 installation."
    python3 "$project_root/Scripts/import_pico_sdk.py"
    unreal_local bash "$engine/Build/BatchFiles/Mac/Build.sh" ChildlikeFunEditor Mac Development \
        "-Project=$project_file" "-Log=$project_root/Saved/Build-Mac.log" "-UBARootDir=$project_root/Saved/UBA" "$@"
}

editor() {
    unreal_local env "ANDROID_HOME=$android_sdk" "ANDROID_SDK_ROOT=$android_sdk" \
        "NDKROOT=$android_ndk" "NDK_ROOT=$android_ndk" "JAVA_HOME=$java_dir" \
        "$engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor" "$project_file" \
        -DDC=ChildlikeProject "-ShaderWorkingDir=$shader_dir" "-UserDir=$local_user" "$@"
}

assets() {
    editor -run=pythonscript "-script=$project_root/Scripts/create_workshop_assets.py" \
        -nullrhi -unattended -nosplash -stdout "-abslog=$project_root/Saved/CreateAssets.log" "$@"
}

smoke() {
    local log="$project_root/Saved/Smoke-Mac.log"
    local run_dir run_log status=0
    mkdir -p "$project_root/Saved"
    run_dir="$(mktemp -d "$project_root/Saved/Smoke.XXXXXX")"
    run_log="$run_dir/Smoke-Mac.log"
    editor -game -nullrhi -unattended -nosplash -nosound -stdout -ChildlikeSmoke \
        "-abslog=$run_log" || status=$?
    [[ -f "$run_log" ]] || fail "Smoke test did not write $run_log (exit $status)."
    mv -f "$run_log" "$log"
    rmdir "$run_dir"
    (( status == 0 )) || fail "Smoke test exited with status $status. See $log."
    grep -Fq 'CHILDLIKE SMOKE PASSED' "$log" || fail "Smoke test did not pass. See $log."
}

android_issues() {
    local issues=0
    local label path
    for label in adb platform build_tools ndk java; do
        case "$label" in
            adb) path="$android_sdk/platform-tools/adb" ;;
            platform) path="$android_sdk/platforms/android-36/android.jar" ;;
            build_tools) path="$android_sdk/build-tools/35.0.1/aapt2" ;;
            ndk) path="$android_ndk/source.properties" ;;
            java) path="$java_dir/bin/java" ;;
        esac
        if [[ -f "$path" ]]; then
            printf 'PASS %s %s\n' "$label" "$path"
        else
            printf 'MISSING %s %s\n' "$label" "$path" >&2
            issues=1
        fi
    done
    if [[ -f "$engine/Build/InstalledBuild.txt" ]]; then
        local target="$engine/Binaries/Android/UnrealGame.target"
        if [[ -f "$target" ]]; then
            printf 'PASS engine_android %s\n' "$target"
        else
            printf 'MISSING engine_android %s\n' "$target" >&2
            issues=1
        fi
    fi
    return "$issues"
}

package_android() {
    local configuration archive
    case "${1:-development}" in
        development) configuration=Development; archive="$project_root/Saved/PICO" ;;
        shipping) configuration=Shipping; archive="$project_root/Saved/PICO/Review" ;;
        *) fail "Usage: Scripts/workshop.sh package [development|shipping]" ;;
    esac
    android_issues || fail "Complete the UE 5.8 Android toolchain and install the Android target platform before packaging."
    python3 "$project_root/Scripts/import_pico_sdk.py"
    export ANDROID_HOME="$android_sdk" ANDROID_SDK_ROOT="$android_sdk" NDKROOT="$android_ndk" NDK_ROOT="$android_ndk" JAVA_HOME="$java_dir"
    mkdir -p "$project_root/Saved/AutomationTool"
    local log_dir
    log_dir="$(mktemp -d "$project_root/Saved/AutomationTool/Run.XXXXXX")"
    printf 'AutomationTool logs %s\n' "$log_dir"
    unreal_local env "uebp_LogFolder=$log_dir" "uebp_FinalLogFolder=$log_dir" \
        "uebp_EngineSavedFolder=$log_dir/Commandlets" \
        bash "$engine/Build/BatchFiles/RunUAT.sh" "-ScriptsForProject=$project_file" BuildCookRun \
        "-project=$project_file" -noP4 -unattended -targetplatform=Android -cookflavor=ASTC \
        "-clientconfig=$configuration" -build -cook -stage -pak -package -archive \
        "-archivedirectory=$archive" \
        "-AdditionalCookerOptions=-ShaderWorkingDir=\"$shader_dir\" -UserDir=\"$local_user\" -DDC=ChildlikeProject"
    local built_apk="$archive/Android_ASTC/ChildlikeFun-arm64.apk"
    if [[ "$configuration" == Shipping ]]; then
        built_apk="$archive/Android_ASTC/ChildlikeFun-Android-Shipping-arm64.apk"
    fi
    [[ -f "$built_apk" ]] || fail "Packaging completed without the expected APK at $built_apk. See $log_dir."
    printf 'PICO APK %s\n' "$built_apk"
}

deploy() {
    need_pico
    local serial="${1:-}"
    local apk="${2:-$apk_path}"
    [[ "$serial" =~ ^emulator-[0-9]+$ ]] || fail "Pass the PICO emulator serial from pico-cli device list."
    [[ -f "$apk" ]] || fail "No APK found at $apk. Run Scripts/workshop.sh package."
    run_pico app install "$apk" -r -d "$serial"
    run_pico app launch "$package" -d "$serial"
    run_pico app info "$package" -d "$serial" --format json
}

cd "$project_root"
case "${1:-}" in
    doctor)
        [[ ! -f "$engine/Build/Build.version" ]] || cat "$engine/Build/Build.version"
        printf '\nDDC %s\nShader work %s\n' "$project_root/DerivedDataCache" "$shader_dir"
        android_status=0
        android_issues || android_status=$?
        if [[ -x "$pico" ]] || command -v pico-cli >/dev/null; then
            need_pico
            run_pico --version
            run_pico emulator doctor
            exit "$android_status"
        else
            fail "PICO CLI is missing."
        fi
        ;;
    install-pico)
        mkdir -p "$tools_dir"
        if [[ ! -x "$pico" ]] && ! command -v pico-cli >/dev/null; then
            pico_package="@picoxr/pico-cli@0.7.0"
            if [[ -f "$project_root/downloads/pico-cli-0.7.0.tgz" ]]; then
                pico_package="$project_root/downloads/pico-cli-0.7.0.tgz"
            fi
            npm install --prefix "$tools_dir/pico" --cache "$tools_dir/npm-cache" "$pico_package"
        fi
        need_pico
        run_pico --version
        run_pico setup --agent-tool codex --region "${CHILDLIKE_PICO_REGION:-cn}" --project "$project_root" --yes
        run_pico doctor
        ;;
    build) shift; engine_build "$@" ;;
    assets) shift; assets "$@" ;;
    editor) shift; editor -nohighdpi "$@" ;;
    play) editor -game -windowed -ResX=1440 -ResY=900 ;;
    smoke) smoke ;;
    package) shift; package_android "$@" ;;
    emulator)
        need_pico
        run_pico emulator doctor
        if [[ -n "${2:-}" ]]; then
            run_pico emulator start --avd ChildlikeFun --location "$2" -y
        else
            run_pico emulator install
            run_pico emulator start --avd ChildlikeFun -y
        fi
        run_pico device list
        ;;
    deploy) shift; deploy "$@" ;;
    sim-play) exec python3 "$project_root/Scripts/play_simulator.py" "$android_sdk/platform-tools/adb" "${2:-emulator-5554}" ;;
    *) fail "Usage: Scripts/workshop.sh {doctor|install-pico|build|assets|editor|play|smoke|package|emulator|deploy|sim-play}" ;;
esac

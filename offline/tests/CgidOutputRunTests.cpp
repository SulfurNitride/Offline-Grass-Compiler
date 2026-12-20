#include "ogc/Cgid.h"
#include "ogc/CgidOutputRun.h"

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace
{
    void Require(bool condition, const char* message)
    {
        if (!condition) {
            std::cerr << "FAILED: " << message << '\n';
            std::exit(EXIT_FAILURE);
        }
    }

    class TestDirectory
    {
    public:
        TestDirectory()
        {
            static std::atomic<std::uint64_t> sequence{};
            const auto nonce = static_cast<std::uint64_t>(
                std::chrono::steady_clock::now().time_since_epoch().count());
            path_ = std::filesystem::temp_directory_path() /
                ("ogc-output-run-test-" + std::to_string(nonce) + '-' +
                    std::to_string(sequence.fetch_add(1)));
            std::error_code error;
            Require(
                std::filesystem::create_directory(path_, error) && !error,
                "create isolated output-run test directory");
        }

        TestDirectory(const TestDirectory&) = delete;
        TestDirectory& operator=(const TestDirectory&) = delete;

        ~TestDirectory()
        {
            std::error_code ignored;
            std::filesystem::remove_all(path_, ignored);
        }

        [[nodiscard]] const std::filesystem::path& Path() const noexcept
        {
            return path_;
        }

    private:
        std::filesystem::path path_;
    };

    ogc::CgidFile BuildCgid(std::string model)
    {
        ogc::CgidFile file;
        ogc::CgidGrassType type;
        type.modelPath = std::move(model);
        type.wavePeriod = 60.0F;
        type.runtimeFormId = 0x00048749u;
        type.uniformScale = 1u;
        ogc::CgidPatch patch;
        patch.center = { 100.0F, -200.0F, 300.0F };
        patch.halfExtent = { 10.0F, 20.0F, 30.0F };
        patch.instanceAux = 54u;
        patch.halfwordStride = 16u;
        patch.packedWords.resize(16u);
        for (std::size_t index = 0; index < patch.packedWords.size(); ++index) {
            patch.packedWords[index] = static_cast<std::uint16_t>(index * 11u);
        }
        type.patches.push_back(std::move(patch));
        file.grassTypes.push_back(std::move(type));
        return file;
    }

    std::vector<std::byte> ReadBytes(const std::filesystem::path& path)
    {
        std::ifstream stream(path, std::ios::binary | std::ios::ate);
        Require(static_cast<bool>(stream), "open published CGID fixture");
        const auto end = stream.tellg();
        Require(end >= 0, "measure published CGID fixture");
        std::vector<std::byte> bytes(static_cast<std::size_t>(end));
        stream.seekg(0, std::ios::beg);
        stream.read(
            reinterpret_cast<char*>(bytes.data()),
            static_cast<std::streamsize>(bytes.size()));
        Require(
            static_cast<bool>(stream) || bytes.empty(),
            "read published CGID fixture");
        return bytes;
    }

    void WriteMarker(const std::filesystem::path& path)
    {
        std::ofstream stream(path, std::ios::binary | std::ios::trunc);
        Require(static_cast<bool>(stream), "create marker fixture");
        stream << "keep";
        Require(static_cast<bool>(stream), "write marker fixture");
    }

    void WriteBytes(
        const std::filesystem::path& path,
        std::span<const std::byte> bytes)
    {
        std::ofstream stream(path, std::ios::binary | std::ios::trunc);
        Require(static_cast<bool>(stream), "open byte fixture");
        stream.write(
            reinterpret_cast<const char*>(bytes.data()),
            static_cast<std::streamsize>(bytes.size()));
        Require(static_cast<bool>(stream), "write byte fixture");
    }

    void TestExactIdentityComparison()
    {
        TestDirectory temporary;
        const auto file = BuildCgid("Landscape\\Grass\\Identity.nif");
        const auto encoded = ogc::EncodeCgid(file);
        Require(static_cast<bool>(encoded), "encode identity fixture");
        const auto destination = temporary.Path() / "identity.cgid";

        const auto missing = ogc::CompareExistingCgidFile(
            destination, encoded.value);
        Require(
            missing.status == ogc::CgidFileIdentityStatus::missing,
            "missing identity candidate is reported without reading");

        WriteBytes(destination, encoded.value);
        const auto identical = ogc::CompareExistingCgidFile(
            destination, encoded.value);
        Require(
            identical && identical.observedBytes == encoded.value.size(),
            "exact identity candidate compares byte-for-byte");

        auto changed = encoded.value;
        changed[0] ^= std::byte{ 0x01 };
        WriteBytes(destination, changed);
        const auto sameSizeMismatch = ogc::CompareExistingCgidFile(
            destination, encoded.value);
        Require(
            sameSizeMismatch.status == ogc::CgidFileIdentityStatus::mismatch &&
                sameSizeMismatch.observedBytes == encoded.value.size(),
            "same-size changed candidate is rejected");

        std::vector<std::byte> malformed(encoded.value.size(), std::byte{ 0 });
        WriteBytes(destination, malformed);
        Require(
            !ogc::DecodeCgid(malformed),
            "malformed existing candidate is not a valid CGID");
        const auto malformedMismatch = ogc::CompareExistingCgidFile(
            destination, encoded.value);
        Require(
            malformedMismatch.status == ogc::CgidFileIdentityStatus::mismatch,
            "malformed candidate is rejected by exact identity comparison");

        auto truncated = encoded.value;
        truncated.resize(truncated.size() - 1u);
        WriteBytes(destination, truncated);
        const auto truncatedMismatch = ogc::CompareExistingCgidFile(
            destination, encoded.value);
        Require(
            truncatedMismatch.status == ogc::CgidFileIdentityStatus::mismatch,
            "truncated candidate is rejected before allocation");

        auto extended = encoded.value;
        extended.push_back(std::byte{ 0xA5 });
        WriteBytes(destination, extended);
        const auto extendedMismatch = ogc::CompareExistingCgidFile(
            destination, encoded.value);
        Require(
            extendedMismatch.status == ogc::CgidFileIdentityStatus::mismatch,
            "extended candidate is rejected before allocation");

        std::error_code error;
        Require(
            std::filesystem::remove(destination, error) && !error,
            "remove regular identity candidate");
        Require(
            std::filesystem::create_directory(destination, error) && !error,
            "create nonregular identity candidate");
        const auto nonregular = ogc::CompareExistingCgidFile(
            destination, encoded.value);
        Require(
            nonregular.status == ogc::CgidFileIdentityStatus::unsafe,
            "directory identity candidate is unsafe");
        Require(
            std::filesystem::remove(destination, error) && !error,
            "remove nonregular identity candidate");

        const auto target = temporary.Path() / "identity-target.cgid";
        WriteBytes(target, encoded.value);
        std::filesystem::create_symlink(target, destination, error);
        if (!error) {
            const auto symlink = ogc::CompareExistingCgidFile(
                destination, encoded.value);
            Require(
                symlink.status == ogc::CgidFileIdentityStatus::unsafe,
                "symlink identity candidate is unsafe");
        }
    }

    void TestResumeReuseAndRevalidation()
    {
        const auto file = BuildCgid("Landscape\\Grass\\Resume.nif");
        const auto second = BuildCgid("Landscape\\Grass\\Resume2.nif");

        TestDirectory temporary;
        const auto grass = temporary.Path() / "Grass";
        auto create = ogc::PrepareCgidOutputRun(grass);
        Require(static_cast<bool>(create), "prepare resume baseline directory");
        const auto baseline = create.run->Publish("Tamriel", 0, 0, file);
        Require(static_cast<bool>(baseline), "publish resume baseline");
        const auto baselinePath = grass / baseline.filename;
        const auto baselineBytes = ReadBytes(baselinePath);

        auto resume = ogc::PrepareCgidOutputRun(
            grass, ogc::CgidOutputRunPolicy::resumeIdentical);
        Require(
            resume && resume.run->Policy() ==
                ogc::CgidOutputRunPolicy::resumeIdentical &&
                resume.run->WriteMode() == ogc::CgidWriteMode::createNew,
            "resume policy uses create-new atomic writes for missing leaves");
        const auto preflight = ogc::CompareExistingCgidFile(
            baselinePath, ogc::EncodeCgid(file).value);
        Require(static_cast<bool>(preflight), "resume preflight exact candidate");
        const auto reused = resume.run->ReuseIdentical(
            "Tamriel", 0, 0, file);
        Require(
            reused && reused.bytesReused == baselineBytes.size() &&
                reused.progress.filesAttempted == 0u &&
                reused.progress.filesReused == 1u &&
                reused.progress.bytesReused == baselineBytes.size(),
            "resume reuses exact existing bytes without a write attempt");
        const auto published = resume.run->Publish("Tamriel", 1, 0, second);
        const auto secondEncoded = ogc::EncodeCgid(second);
        Require(static_cast<bool>(secondEncoded), "encode missing resume fixture");
        Require(
            published && published.progress.filesAttempted == 1u &&
                published.progress.filesPublished == 1u &&
                published.progress.filesReused == 1u &&
                published.progress.bytesPublished == secondEncoded.value.size() &&
                published.progress.bytesReused == baselineBytes.size(),
            "resume publishes only a missing planned leaf");
        Require(
            ReadBytes(baselinePath) == baselineBytes,
            "resume never overwrites an identical existing leaf");

        TestDirectory mismatchDirectory;
        const auto mismatchGrass = mismatchDirectory.Path() / "Grass";
        auto mismatchCreate = ogc::PrepareCgidOutputRun(mismatchGrass);
        Require(static_cast<bool>(mismatchCreate), "prepare mismatch directory");
        const auto mismatchPublished = mismatchCreate.run->Publish(
            "Tamriel", 0, 0, file);
        Require(static_cast<bool>(mismatchPublished), "publish mismatch baseline");
        const auto mismatchPath = mismatchGrass / mismatchPublished.filename;
        const auto beforeMismatch = ReadBytes(mismatchPath);
        auto changed = beforeMismatch;
        changed[0] ^= std::byte{ 0x01 };
        WriteBytes(mismatchPath, changed);
        auto mismatchResume = ogc::PrepareCgidOutputRun(
            mismatchGrass, ogc::CgidOutputRunPolicy::resumeIdentical);
        Require(static_cast<bool>(mismatchResume), "prepare mismatch resume");
        const auto mismatch = mismatchResume.run->ReuseIdentical(
            "Tamriel", 0, 0, file);
        Require(
            !mismatch && mismatch.progress.filesAttempted == 0u &&
                mismatch.progress.filesReused == 0u &&
                mismatch.progress.filesRevalidationFailed == 1u &&
                ReadBytes(mismatchPath) == changed,
            "resume rejects changed bytes without overwriting them");

        TestDirectory disappearingDirectory;
        const auto disappearingGrass = disappearingDirectory.Path() / "Grass";
        auto disappearingCreate = ogc::PrepareCgidOutputRun(disappearingGrass);
        Require(static_cast<bool>(disappearingCreate), "prepare disappearing directory");
        const auto disappearingPublished = disappearingCreate.run->Publish(
            "Tamriel", 0, 0, file);
        Require(static_cast<bool>(disappearingPublished), "publish disappearing baseline");
        const auto disappearingPath =
            disappearingGrass / disappearingPublished.filename;
        auto disappearingResume = ogc::PrepareCgidOutputRun(
            disappearingGrass, ogc::CgidOutputRunPolicy::resumeIdentical);
        Require(static_cast<bool>(disappearingResume), "prepare disappearing resume");
        const auto expected = ogc::EncodeCgid(file);
        Require(static_cast<bool>(expected), "encode disappearing expected bytes");
        Require(
            static_cast<bool>(ogc::CompareExistingCgidFile(
                disappearingPath, expected.value)),
            "disappearing candidate is identical during preflight");
        std::error_code error;
        Require(
            std::filesystem::remove(disappearingPath, error) && !error,
            "remove candidate between preflight and final validation");
        const auto disappeared = disappearingResume.run->ReuseIdentical(
            "Tamriel", 0, 0, file);
        Require(
            !disappeared &&
                disappeared.progress.filesRevalidationFailed == 1u &&
                disappeared.progress.filesAttempted == 0u,
            "resume rejects a candidate that disappears before final validation");

        TestDirectory misuseDirectory;
        auto misuse = ogc::PrepareCgidOutputRun(
            misuseDirectory.Path() / "Grass");
        Require(static_cast<bool>(misuse), "prepare non-resume misuse directory");
        const auto misuseResult = misuse.run->ReuseIdentical(
            "Tamriel", 0, 0, file);
        Require(
            !misuseResult && misuseResult.progress.filesRevalidationFailed == 1u,
            "identical reuse rejects a non-resume policy");
    }

    void TestCreateNoClobberAndProgress()
    {
        TestDirectory temporary;
        const auto grass = temporary.Path() / "Grass";
        auto prepared = ogc::PrepareCgidOutputRun(grass);
        Require(prepared && prepared.directoryCreated, "create exact Grass directory");
        Require(
            prepared.run->Directory() == grass &&
                prepared.run->WriteMode() == ogc::CgidWriteMode::createNew,
            "prepared run retains directory and default mode");

        const auto nested = grass / "unrelated";
        std::error_code error;
        Require(
            std::filesystem::create_directory(nested, error) && !error,
            "create unrelated cache directory fixture");
        const auto marker = nested / "keep.txt";
        WriteMarker(marker);

        const auto file = BuildCgid("Landscape\\Grass\\One.nif");
        const auto encoded = ogc::EncodeCgid(file);
        Require(static_cast<bool>(encoded), "encode output-run fixture");
        const auto first = prepared.run->Publish("Tamriel", 2, -14, file);
        Require(
            first && first.filename == "Tamrielx0002y-014.cgid" &&
                first.bytesPublished == encoded.value.size(),
            "publish first validated CGID through run");
        Require(
            first.progress.filesAttempted == 1u &&
                first.progress.filesPublished == 1u &&
                first.progress.filesFailed == 0u &&
                first.progress.bytesPublished == encoded.value.size() &&
                !first.progress.byteCountSaturated,
            "successful publication returns progress snapshot");

        const auto destination = grass / first.filename;
        const auto original = ReadBytes(destination);
        const auto refused = prepared.run->Publish("Tamriel", 2, -14, file);
        Require(!refused, "default run refuses existing final file");
        Require(
            refused.progress.filesAttempted == 2u &&
                refused.progress.filesPublished == 1u &&
                refused.progress.filesFailed == 1u &&
                refused.progress.bytesPublished == encoded.value.size(),
            "failed publication returns cumulative progress snapshot");
        Require(ReadBytes(destination) == original, "no-clobber preserves final bytes");
        Require(
            std::filesystem::is_regular_file(marker),
            "run never removes unrelated nested cache content");

        const auto unsafeName = prepared.run->Publish("../Tamriel", 0, 0, file);
        Require(!unsafeName, "run rejects unsafe cache filename input");
        Require(
            prepared.run->Progress().filesAttempted == 3u &&
                prepared.run->Progress().filesPublished == 1u &&
                prepared.run->Progress().filesFailed == 2u,
            "run counters include pre-publication failures");
    }

    void TestExplicitReplace()
    {
        TestDirectory temporary;
        const auto grass = temporary.Path() / "Grass";
        auto create = ogc::PrepareCgidOutputRun(grass);
        Require(static_cast<bool>(create), "prepare create run for replace fixture");
        const auto first = BuildCgid("Landscape\\Grass\\First.nif");
        Require(
            static_cast<bool>(create.run->Publish("Tamriel", 0, 0, first)),
            "publish replace baseline");

        auto replace = ogc::PrepareCgidOutputRun(
            grass, ogc::CgidWriteMode::replaceExisting);
        Require(
            replace && !replace.directoryCreated,
            "prepare explicit replace run on existing Grass directory");
        const auto second = BuildCgid("Landscape\\Grass\\Second.nif");
        const auto encoded = ogc::EncodeCgid(second);
        Require(static_cast<bool>(encoded), "encode replacement fixture");
        const auto published = replace.run->Publish("Tamriel", 0, 0, second);
        Require(
            published && published.progress.filesPublished == 1u &&
                published.progress.filesFailed == 0u,
            "explicit run atomically replaces final file");
        Require(
            ReadBytes(grass / published.filename) == encoded.value,
            "explicit replacement publishes exact bytes");
    }

    void TestUnsafeDirectoryPaths()
    {
        TestDirectory temporary;
        const auto& root = temporary.Path();
        Require(
            !ogc::PrepareCgidOutputRun("Grass"),
            "relative Grass directory is rejected");
        Require(
            !ogc::PrepareCgidOutputRun(root / "Output"),
            "directory not named exact Grass is rejected");
        Require(
            !ogc::PrepareCgidOutputRun(root / "missing" / "Grass") &&
                !std::filesystem::exists(root / "missing"),
            "missing parents are rejected without recursive creation");
        Require(
            !ogc::PrepareCgidOutputRun(root / "component" / ".." / "Grass"),
            "dot traversal is rejected before normalization");

        const auto fileParent = root / "file-parent";
        WriteMarker(fileParent);
        Require(
            !ogc::PrepareCgidOutputRun(fileParent / "Grass"),
            "non-directory parent is rejected");

        const auto fileCase = root / "file-case";
        std::error_code error;
        Require(
            std::filesystem::create_directory(fileCase, error) && !error,
            "create regular-final parent fixture");
        const auto fileGrass = fileCase / "Grass";
        WriteMarker(fileGrass);
        Require(
            !ogc::PrepareCgidOutputRun(fileGrass) &&
                std::filesystem::is_regular_file(fileGrass),
            "existing non-directory Grass path is rejected and retained");

        const auto targetParent = root / "target-parent";
        const auto linkParent = root / "link-parent";
        error.clear();
        Require(
            std::filesystem::create_directory(targetParent, error) && !error,
            "create parent symlink target fixture");
        std::filesystem::create_directory_symlink(
            targetParent, linkParent, error);
        if (!error) {
            Require(
                !ogc::PrepareCgidOutputRun(linkParent / "Grass") &&
                    !std::filesystem::exists(targetParent / "Grass"),
                "symlink parent is rejected without creating through it");
        }

        const auto linkCase = root / "link-case";
        const auto actualGrass = root / "actual-grass";
        error.clear();
        Require(
            std::filesystem::create_directory(linkCase, error) && !error,
            "create final symlink parent fixture");
        error.clear();
        Require(
            std::filesystem::create_directory(actualGrass, error) && !error,
            "create final symlink target fixture");
        const auto linkedGrass = linkCase / "Grass";
        std::filesystem::create_directory_symlink(
            actualGrass, linkedGrass, error);
        if (!error) {
            Require(
                !ogc::PrepareCgidOutputRun(linkedGrass) &&
                    std::filesystem::is_directory(actualGrass),
                "symlink Grass destination is rejected and retained");
        }
    }

    void TestInvalidPublicModes()
    {
        TestDirectory temporary;
        const auto policyGrass = temporary.Path() / "policy" / "Grass";
        const auto invalidPolicy = static_cast<ogc::CgidOutputRunPolicy>(
            0xFFu);
        const auto rejectedPolicy = ogc::PrepareCgidOutputRun(
            policyGrass, invalidPolicy);
        Require(
            !rejectedPolicy &&
                rejectedPolicy.error == "unknown CGID output policy" &&
                !std::filesystem::exists(policyGrass.parent_path()),
            "unknown output policy is rejected before filesystem preparation");

        const auto modeGrass = temporary.Path() / "mode" / "Grass";
        const auto invalidMode = static_cast<ogc::CgidWriteMode>(0xFFu);
        const auto rejectedMode = ogc::PrepareCgidOutputRun(
            modeGrass, invalidMode);
        Require(
            !rejectedMode &&
                rejectedMode.error == "unknown CGID output write mode" &&
                !std::filesystem::exists(modeGrass.parent_path()),
            "unknown compatibility write mode is rejected before preparation");
    }

    void TestDirectoryRevalidationBeforePublish()
    {
        const auto file = BuildCgid("Landscape\\Grass\\One.nif");

        TestDirectory fileReplacement;
        const auto fileGrass = fileReplacement.Path() / "Grass";
        auto fileRun = ogc::PrepareCgidOutputRun(fileGrass);
        Require(static_cast<bool>(fileRun), "prepare directory revalidation run");
        std::error_code error;
        Require(
            std::filesystem::remove(fileGrass, error) && !error,
            "remove empty owned Grass test directory");
        WriteMarker(fileGrass);
        const auto nonDirectory = fileRun.run->Publish("Tamriel", 1, 1, file);
        Require(
            !nonDirectory && nonDirectory.progress.filesAttempted == 1u &&
                nonDirectory.progress.filesFailed == 1u &&
                std::filesystem::is_regular_file(fileGrass),
            "publication rejects a directory replaced by a regular file");

        TestDirectory symlinkReplacement;
        const auto linkedGrass = symlinkReplacement.Path() / "Grass";
        auto symlinkRun = ogc::PrepareCgidOutputRun(linkedGrass);
        Require(static_cast<bool>(symlinkRun), "prepare symlink revalidation run");
        error.clear();
        Require(
            std::filesystem::remove(linkedGrass, error) && !error,
            "remove second empty owned Grass test directory");
        const auto target = symlinkReplacement.Path() / "target";
        Require(
            std::filesystem::create_directory(target, error) && !error,
            "create revalidation symlink target fixture");
        std::filesystem::create_directory_symlink(target, linkedGrass, error);
        if (!error) {
            const auto symlink = symlinkRun.run->Publish("Tamriel", 1, 1, file);
            Require(
                !symlink && symlink.progress.filesFailed == 1u &&
                    std::filesystem::is_empty(target),
                "publication revalidation rejects a replacement symlink");
        }
    }
}

namespace
{
    // Stage writes and verifies a temporary file; Commit publishes it in
    // order. Dropping a staged file removes its temporary file.
    void TestStageAndCommit()
    {
        TestDirectory temporary;
        const auto grass = temporary.Path() / "Grass";
        auto prepared = ogc::PrepareCgidOutputRun(grass);
        Require(static_cast<bool>(prepared), "prepare run for staging");
        const auto file = BuildCgid("Landscape\\Grass\\One.nif");
        const auto encoded = ogc::EncodeCgid(file);
        // Files directly in Grass, and staged files (in .ogc-staging-*).
        const auto entries = [&] {
            std::size_t count = 0;
            for (const auto& entry : std::filesystem::directory_iterator(grass)) {
                count += entry.is_regular_file() ? 1u : 0u;
            }
            return count;
        };
        const auto stagingFolders = [&] {
            std::vector<std::filesystem::path> folders;
            for (const auto& entry : std::filesystem::directory_iterator(grass)) {
                if (entry.is_directory() &&
                    entry.path().filename().string().starts_with(".ogc-staging-")) {
                    folders.push_back(entry.path());
                }
            }
            return folders;
        };
        const auto stagedFiles = [&] {
            std::size_t count = 0;
            for (const auto& folder : stagingFolders()) {
                for ([[maybe_unused]] const auto& entry : std::filesystem::directory_iterator(folder)) {
                    ++count;
                }
            }
            return count;
        };

        auto first = prepared.run->Stage("Tamriel", 1, 2, file);
        auto dropped = prepared.run->Stage("Tamriel", 3, 4, file);
        Require(first && dropped, "stage two files");
        Require(entries() == 0u && stagingFolders().size() == 1u && stagedFiles() == 2u,
            "staging writes temporary files into one staging folder");
        Require(!std::filesystem::exists(grass / "Tamrielx0001y0002.cgid"),
            "staging does not publish");
        Require(prepared.run->Progress().filesAttempted == 0u,
            "staging is not an attempt");

        const auto published = prepared.run->Commit(first, "Tamriel", 1, 2);
        Require(published && published.filename == "Tamrielx0001y0002.cgid" &&
                published.bytesPublished == encoded.value.size(),
            "commit publishes the staged file");
        Require(ReadBytes(grass / published.filename) == encoded.value,
            "committed bytes are the encoding");
        Require(published.progress.filesAttempted == 1u &&
                published.progress.filesPublished == 1u,
            "commit counts the attempt");

        dropped = {};
        Require(entries() == 1u && stagedFiles() == 0u,
            "a dropped staged file leaves nothing behind");

        // Create-new: a destination that appears after staging is refused by
        // the no-replace rename, and the temporary file is removed with the
        // staged result.
        {
            auto late = prepared.run->Stage("Tamriel", 5, 6, file);
            Require(static_cast<bool>(late), "stage before the destination exists");
            WriteMarker(grass / "Tamrielx0005y0006.cgid");
            const auto refused = prepared.run->Commit(late, "Tamriel", 5, 6);
            Require(!refused && refused.progress.filesFailed == 1u &&
                    refused.error == "CGID destination already exists",
                "commit refuses a destination created after staging");
            Require(ReadBytes(grass / "Tamrielx0005y0006.cgid") != encoded.value,
                "the refused destination is untouched");
        }
        Require(entries() == 2u && stagedFiles() == 0u,
            "the refused temporary file is removed");
        // A directory planted at a destination is refused the same way.
        {
            auto late = prepared.run->Stage("Tamriel", 7, 8, file);
            std::filesystem::create_directory(grass / "Tamrielx0007y0008.cgid");
            const auto refused = prepared.run->Commit(late, "Tamriel", 7, 8);
            Require(!refused && std::filesystem::is_directory(grass / "Tamrielx0007y0008.cgid"),
                "commit refuses a directory at the destination");
        }

        // A staging failure surfaces at its commit, counted as a failure.
        auto unsafe = prepared.run->Stage("../Tamriel", 0, 0, file);
        Require(!unsafe, "staging rejects an unsafe name");
        const auto failed = prepared.run->Commit(unsafe, "../Tamriel", 0, 0);
        Require(!failed && prepared.run->Progress().filesAttempted == 4u &&
                prepared.run->Progress().filesFailed == 3u,
            "a staging failure is a failed attempt at commit");

        // The staging folder goes with the run.
        prepared.run->RemoveStaging();
        Require(stagingFolders().empty(), "RemoveStaging removes the staging folder");
        {
            // Without a staging folder, temporary files go beside their
            // destinations, as before.
            auto again = prepared.run->Stage("Tamriel", 9, 9, file);
            Require(again && stagingFolders().empty() && entries() == 3u,
                "staging after RemoveStaging writes beside the destination");
            const auto committed = prepared.run->Commit(again, "Tamriel", 9, 9);
            Require(committed && entries() == 3u, "and still commits");
        }
    }
}

int main()
{
    TestExactIdentityComparison();
    TestResumeReuseAndRevalidation();
    TestCreateNoClobberAndProgress();
    TestExplicitReplace();
    TestUnsafeDirectoryPaths();
    TestInvalidPublicModes();
    TestDirectoryRevalidationBeforePublish();
    TestStageAndCommit();
    std::cout << "CGID output-run tests passed\n";
    return EXIT_SUCCESS;
}

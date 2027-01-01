#pragma once

#include <climits>
#include <limits>

//A complete, constant-animation model. Offsets are laid out independently of the validator.
struct StudioFixture
{
    studiohdr_t               header = MakeStudioHeader();
    std::vector<std::uint8_t> bytes  = std::vector<std::uint8_t>(sizeof(studiohdr_t));

    template <class T> int Append(const T& value)
    {
        const auto offset = static_cast<int>(bytes.size());
        bytes.resize(bytes.size() + sizeof(value));
        std::memcpy(bytes.data() + offset, &value, sizeof(value));
        return offset;
    }

    template <class T> T Read(int offset) const
    {
        T value{};
        std::memcpy(&value, bytes.data() + offset, sizeof(value));
        return value;
    }

    template <class T> void Write(int offset, const T& value)
    {
        std::memcpy(bytes.data() + offset, &value, sizeof(value));
    }

    void Finish()
    {
        header.length = static_cast<int>(bytes.size());
        Write(0, header);
    }

    template <class T> int AppendStructure(const T& value)
    {
        const int offset = header.texturedataindex;
        bytes.insert(bytes.begin() + offset, sizeof(T), 0);
        Write(offset, value);
        header.texturedataindex += sizeof(T);
        auto texture = Read<mstudiotexture_t>(header.textureindex);
        texture.index += sizeof(T);
        Write(header.textureindex, texture);
        Finish();
        return offset;
    }

    StudioFixture()
    {
        mstudiobone_t bone{};
        bone.parent = -1;
        for (auto& controller : bone.bonecontroller) controller = -1;
        header.numbones      = 1;
        header.boneindex     = Append(bone);
        header.numseqgroups  = 1;
        header.seqgroupindex = Append(mstudioseqgroup_t{});
        mstudioseqdesc_t sequence{};
        sequence.numframes = 2;
        sequence.numblends = 1;
        header.numseq      = 1;
        header.seqindex    = Append(sequence);
        sequence.animindex = Append(mstudioanim_t{});
        Write(header.seqindex, sequence);

        mstudiobodyparts_t body{};
        body.base            = 1;
        body.nummodels       = 1;
        header.numbodyparts  = 1;
        header.bodypartindex = Append(body);
        mstudiomodel_t model{};
        body.modelindex = Append(model);
        Write(header.bodypartindex, body);
        model.numverts      = 3;
        model.numnorms      = 1;
        model.vertindex     = Append(std::array<float, 9>{});
        model.normindex     = Append(std::array<float, 3>{});
        model.vertinfoindex = Append(std::array<std::uint8_t, 3>{});
        model.norminfoindex = Append(std::uint8_t{});
        model.nummesh       = 1;
        mstudiomesh_t mesh{};
        mesh.numtris    = 1;
        mesh.numnorms   = 1;
        model.meshindex = Append(mesh);
        mesh.triindex   = Append(std::array<std::int16_t, 14>{3, 0, 0, 0, 0, 1, 0, 0, 0, 2, 0, 0, 0, 0});
        Write(model.meshindex, mesh);
        Write(body.modelindex, model);

        mstudiotexture_t texture{};
        texture.width = texture.height = 4;
        header.numtextures             = 1;
        header.textureindex            = Append(texture);
        header.numskinref = header.numskinfamilies = 1;
        header.skinindex                           = Append(std::int16_t{});
        header.texturedataindex = texture.index = Append(std::array<std::uint8_t, 16 + 768>{});
        Write(header.textureindex, texture);
        Finish();
    }
};

void CheckStudioRegressions(IUtilAssetsIntegrity& api)
{
    using Reason = UtilAssetsIntegrityCheckReason;
    auto valid   = StudioFixture{};
    Expect(Reason::OK, api.CheckStudioModel(valid.bytes.data(), valid.bytes.size(), nullptr), "complete model");
    for (const bool bIsSvEngine : {false, true})
    {
        //Some Counter-Strike models have extra newlines after the last palette.
        auto padded = valid;
        padded.bytes.insert(padded.bytes.end(), {'\n', '\n', '\n', '\n'});
        Expect(Reason::OK, api.CheckStudioModel(padded.bytes.data(), padded.bytes.size(), nullptr, bIsSvEngine), "trailing bytes after IDST data");

        --padded.header.length;
        padded.Write(0, padded.header);
        Expect(Reason::OutOfBound, api.CheckStudioModel(padded.bytes.data(), padded.bytes.size(), nullptr, bIsSvEngine), "palette extends past declared IDST length");

        auto header = MakeStudioHeader();
        --header.length;
        Expect(Reason::OutOfBound, api.CheckStudioModel(&header, sizeof(header), nullptr, bIsSvEngine), "IDST length smaller than header");
    }
    {
        auto file = valid;
        auto body = file.Read<mstudiobodyparts_t>(file.header.bodypartindex);
        std::memset(body.name, 'b', sizeof(body.name));
        file.Write(file.header.bodypartindex, body);

        mstudioattachment_t attachment{};
        std::memset(attachment.name, 'a', sizeof(attachment.name));
        file.header.numattachments  = 1;
        file.header.attachmentindex = file.AppendStructure(attachment);

        mstudiobonecontroller_t controller{};
        controller.bone                 = file.header.numbones;
        file.header.numbonecontrollers  = 1;
        file.header.bonecontrollerindex = file.AppendStructure(controller);

        std::array<mstudioseqgroup_t, 2> groups{};
        for (auto& group : groups)
            std::memset(group.label, 'l', sizeof(group.label));
        std::memset(groups[0].name, 'n', sizeof(groups[0].name));
        file.header.numseqgroups  = static_cast<int>(groups.size());
        file.header.seqgroupindex = file.AppendStructure(groups);
        file.Finish();
        Expect(Reason::OK, api.CheckStudioModel(file.bytes.data(), file.bytes.size(), nullptr), "unused Studio metadata ignored");

        std::memset(groups[1].name, 'n', sizeof(groups[1].name));
        file.Write(file.header.seqgroupindex, groups);
        Expect(Reason::OutOfBound, api.CheckStudioModel(file.bytes.data(), file.bytes.size(), nullptr), "external sequence group filename requires a terminator");
    }
    {
        auto file     = valid;
        auto seq      = file.Read<mstudioseqdesc_t>(file.header.seqindex);
        seq.numpivots = seq.eventindex = file.header.texturedataindex;
        seq.pivotindex                 = file.header.length;
        file.Write(file.header.seqindex, seq);
        Expect(Reason::OK, api.CheckStudioModel(file.bytes.data(), file.bytes.size(), nullptr), "unused foot pivot fields ignored");

        seq.numevents = 1;
        file.Write(file.header.seqindex, seq);
        Expect(Reason::OutOfBound, api.CheckStudioModel(file.bytes.data(), file.bytes.size(), nullptr), "event table outside kept structure");
    }
    {
        auto file     = valid;
        auto seq      = file.Read<mstudioseqdesc_t>(file.header.seqindex);
        seq.numblends = 9;
        seq.animindex = file.AppendStructure(std::array<mstudioanim_t, 9>{});
        file.Write(file.header.seqindex, seq);
        file.Finish();
        Expect(Reason::OK, api.CheckStudioModel(file.bytes.data(), file.bytes.size(), nullptr), "Counter-Strike nine-way blends");
    }
    {
        //Counter-Strike's v_knife.mdl names its source path in all 64 bytes, without a terminator.
        auto file = valid;
        std::memset(file.header.name, 'a', sizeof(file.header.name));
        file.Finish();
        Expect(Reason::OK, api.CheckStudioModel(file.bytes.data(), file.bytes.size(), nullptr), "header name filling its field");
    }
    for (const bool bTextureOnly : {false, true})
    {
        auto                                             file = valid;
        std::array<mstudiotexture_t, MAXSTUDIOSKINS + 1> textures{};
        for (auto& texture : textures)
        {
            texture.width = texture.height = 4;
            texture.index                  = file.header.texturedataindex + sizeof(textures);
        }
        file.header.textureindex = file.AppendStructure(textures);
        if (bTextureOnly)
        {
            file.header.numbones = file.header.boneindex = 0;
            file.header.numseq = file.header.seqindex = 0;
            file.header.numseqgroups = file.header.seqgroupindex = 0;
            file.header.numbodyparts = file.header.bodypartindex = 0;
        }
        constexpr int s_RemapCacheCapacity = 32;
        for (const int count : {s_RemapCacheCapacity, s_RemapCacheCapacity + 1, s_RemapCacheCapacity + 2, MAXSTUDIOSKINS - 1, MAXSTUDIOSKINS, MAXSTUDIOSKINS + 1})
        {
            file.header.numtextures = count;
            file.Write(file.header.skinindex, static_cast<std::int16_t>(count - 1));
            file.Finish();
            const auto expected = count <= MAXSTUDIOSKINS ? Reason::OK : Reason::OutOfBound;
            Expect(expected, api.CheckStudioModel(file.bytes.data(), file.bytes.size(), nullptr), "MDL and T.mdl texture limits are independent of remap cache capacity");
            file.Write(file.header.skinindex, static_cast<std::int16_t>(count));
            Check(api.CheckStudioModel(file.bytes.data(), file.bytes.size(), nullptr) != Reason::OK, "skin reference at texture count rejected");
            file.Write(file.header.skinindex, std::int16_t{-1});
            Check(api.CheckStudioModel(file.bytes.data(), file.bytes.size(), nullptr) != Reason::OK, "negative skin reference rejected");
        }
    }
    const auto reject = [&](auto patch, const char* name) {
        auto file = valid;
        patch(file);
        file.Finish();
        UtilAssetsIntegrityCheckResult_StudioModel result;
        Check(api.CheckStudioModel(file.bytes.data(), file.bytes.size(), &result) != Reason::OK, name);
        Check(result.ReasonStr[0] != 0, "invalid model has diagnostic");
    };
    reject([](auto& f) { f.header.numhitboxes = 1; f.header.hitboxindex = static_cast<int>(f.bytes.size()); }, "hitbox table at EOF");
    reject([](auto& f) { f.header.numbonecontrollers = 2; f.header.bonecontrollerindex = f.header.texturedataindex - sizeof(mstudiobonecontroller_t); }, "controller table uses controller count");
    reject([](auto& f) { f.header.numskinref = INT_MAX; f.header.numskinfamilies = INT_MAX; }, "skin count multiplication overflow");
    reject([](auto& f) { f.header.numskinref = -1; f.header.numskinfamilies = 0; }, "negative count with empty family table");
    reject([](auto& f) { auto t = f.template Read<mstudiotexture_t>(f.header.textureindex); t.width = t.height = INT_MAX; f.Write(f.header.textureindex, t); }, "texture multiplication overflow");
    reject([](auto& f) { f.bytes.pop_back(); }, "palette truncated by one byte");
    reject([](auto& f) { auto b = f.template Read<mstudiobodyparts_t>(f.header.bodypartindex); b.base = 0; f.Write(f.header.bodypartindex, b); }, "zero bodypart base");
    reject([](auto& f) { auto b = f.template Read<mstudiobodyparts_t>(f.header.bodypartindex); b.nummodels = 0; f.Write(f.header.bodypartindex, b); }, "zero bodypart models");
    reject([](auto& f) { auto b = f.template Read<mstudiobone_t>(f.header.boneindex); b.parent = 0; f.Write(f.header.boneindex, b); }, "cyclic bone hierarchy");
    reject([](auto& f) { auto b = f.template Read<mstudiobone_t>(f.header.boneindex); b.bonecontroller[0] = 0; f.Write(f.header.boneindex, b); }, "bone controller slot without controller");
    reject([](auto& f) { auto s = f.template Read<mstudioseqdesc_t>(f.header.seqindex); s.seqgroup = 16; f.Write(f.header.seqindex, s); }, "sequence group beyond cache");
    reject([](auto& f) { auto s = f.template Read<mstudioseqdesc_t>(f.header.seqindex); s.motionbone = f.header.numbones; f.Write(f.header.seqindex, s); }, "motion bone at count");
    reject([](auto& f) { f.header.numattachments = 1; f.header.attachmentindex = static_cast<int>(f.bytes.size()); }, "attachment table at EOF");
    reject([](auto& f) { f.header.numtransitions = INT_MAX; }, "transition count overflow");
    reject([](auto& f) {
        auto b    = f.template Read<mstudiobodyparts_t>(f.header.bodypartindex);
        auto m    = f.template Read<mstudiomodel_t>(b.modelindex);
        auto mesh = f.template Read<mstudiomesh_t>(m.meshindex);
        f.Write(mesh.triindex + sizeof(std::int16_t), static_cast<std::int16_t>(m.numverts));
    },
           "triangle vertex at count");
    reject([](auto& f) {
        auto s      = f.template Read<mstudioseqdesc_t>(f.header.seqindex);
        auto a      = f.template Read<mstudioanim_t>(s.animindex);
        a.offset[0] = static_cast<unsigned short>(f.header.texturedataindex - s.animindex);
        f.Write(s.animindex, a);
    },
           "position animation channel outside kept data");

    //The legacy checker read the next count without ensuring a short remained.
    reject([](auto& f) {
        auto b        = f.template Read<mstudiobodyparts_t>(f.header.bodypartindex);
        auto m        = f.template Read<mstudiomodel_t>(b.modelindex);
        auto mesh     = f.template Read<mstudiomesh_t>(m.meshindex);
        mesh.triindex = f.header.texturedataindex - sizeof(std::int16_t);
        f.Write(mesh.triindex, std::int16_t{1});
        f.Write(m.meshindex, mesh);
    },
           "unterminated triangle commands");

    studioseqhdr_t group{};
    std::memcpy(&group.id, "IDSQ", 4);
    group.version = 10;
    group.length  = sizeof(group);
    Expect(Reason::OK, api.CheckStudioModel(&group, sizeof(group), nullptr), "actual 76-byte IDSQ header");
    std::memset(group.name, 'a', sizeof(group.name));
    Expect(Reason::OK, api.CheckStudioModel(&group, sizeof(group), nullptr), "IDSQ name filling its field");
    ++group.length;
    Check(api.CheckStudioModel(&group, sizeof(group), nullptr) != Reason::OK, "IDSQ declared length beyond input");
    Check(api.CheckStudioModel(nullptr, sizeof(studiohdr_t), nullptr) != Reason::OK, "null model with nonzero length");

    //An unterminated event string ends exactly at a guard page. A bounded scan must reject it without reading byte N.
    auto eventFile               = valid;
    eventFile.header.numtextures = eventFile.header.textureindex = eventFile.header.texturedataindex = 0;
    eventFile.header.numskinref = eventFile.header.numskinfamilies = eventFile.header.skinindex = 0;
    auto           sequence                                                                     = eventFile.Read<mstudioseqdesc_t>(eventFile.header.seqindex);
    mstudioevent_t event{};
    std::memset(event.options, 'a', sizeof(event.options));
    sequence.eventindex = eventFile.Append(event);
    sequence.numevents  = 1;
    eventFile.Write(eventFile.header.seqindex, sequence);
    eventFile.Finish();
    SYSTEM_INFO info{};
    GetSystemInfo(&info);
    auto* pages = static_cast<byte*>(VirtualAlloc(nullptr, info.dwPageSize * 2, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    if (!pages) throw std::runtime_error("guard page allocation failed");
    DWORD      oldProtect{};
    const bool protectedPage = VirtualProtect(pages + info.dwPageSize, info.dwPageSize, PAGE_NOACCESS, &oldProtect) != 0;
    Check(protectedPage && eventFile.bytes.size() < info.dwPageSize, "guard page setup");
    if (protectedPage && eventFile.bytes.size() < info.dwPageSize)
    {
        auto* data = pages + info.dwPageSize - eventFile.bytes.size();
        std::memcpy(data, eventFile.bytes.data(), eventFile.bytes.size());
        Check(api.CheckStudioModel(data, eventFile.bytes.size(), nullptr) != Reason::OK, "event string at guard page");
    }
    VirtualFree(pages, 0, MEM_RELEASE);
}

//A model whose given animation channel starts with the given words, in a sequence of numframes. The last word is also
//the last one of the kept structure.
StudioFixture MakeAnimatedModel(const std::vector<std::int16_t>& words, int numframes, int& runOffset, int channel = 0)
{
    StudioFixture file;
    runOffset = file.header.texturedataindex;
    for (const auto word : words)
        file.AppendStructure(word);

    auto sequence      = file.Read<mstudioseqdesc_t>(file.header.seqindex);
    sequence.numframes = numframes;
    file.Write(file.header.seqindex, sequence);

    mstudioanim_t animation{};
    animation.offset[channel] = static_cast<unsigned short>(runOffset - sequence.animindex);
    file.Write(sequence.animindex, animation);
    return file;
}

constexpr std::int16_t MakeSpan(int valid, int total)
{
    return static_cast<std::int16_t>((total << 8) | valid);
}

//A last span right at the end of the kept structure, past which the animators read at the sequence's last frame.
void CheckStudioLookaheadNormalization(IUtilAssetsIntegrity& api)
{
    using Reason                = UtilAssetsIntegrityCheckReason;
    constexpr int maxSpanFrames = 255;
    constexpr int zRotation     = 5;
    const auto    firstSpan     = MakeSpan(2, 2);
    const int     secondSpan    = 3 * static_cast<int>(sizeof(std::int16_t));
    int           runOffset     = 0;

    struct Repair
    {
        const char*               name;
        std::vector<std::int16_t> words;
        int                       numframes;
        int                       spanOffset;
        std::int16_t              repairedSpan;
    };

    const Repair repairs[] = {
        {"held sample of a whole sequence", {MakeSpan(1, 26), 30}, 26, 0, MakeSpan(1, 27)},
        {"sequence of one frame", {MakeSpan(1, 1), 30}, 1, 0, MakeSpan(1, 2)},
        {"span with a sample for each frame", {firstSpan, 10, 20}, 2, 0, MakeSpan(2, 3)},
        {"span after another one", {firstSpan, 10, 20, MakeSpan(1, 2), 30}, 4, secondSpan, MakeSpan(1, 3)},
        {"structure that ends inside the lookahead", {MakeSpan(1, 26), 30, 0}, 26, 0, MakeSpan(1, 27)},
        {"largest count that can be extended", {MakeSpan(1, maxSpanFrames - 1), 30}, maxSpanFrames - 1, 0, MakeSpan(1, maxSpanFrames)},
        {"lost frame count at the end of the structure", {firstSpan, 10, 20, MakeSpan(244, 0), 30}, 4, secondSpan, MakeSpan(1, 3)},
    };

    for (const bool bIsSvEngine : {false, true})
    {
        const auto normalize = [&](StudioFixture& file) {
            return api.CheckAndNormalizeStudioModel(file.bytes.data(), file.bytes.size(), nullptr, bIsSvEngine);
        };
        const auto check = [&](const StudioFixture& file) {
            return api.CheckStudioModel(file.bytes.data(), file.bytes.size(), nullptr, bIsSvEngine);
        };
        const auto refuse = [&](const std::vector<std::int16_t>& words, int numframes, const char* name) {
            auto       file     = MakeAnimatedModel(words, numframes, runOffset);
            const auto original = file.bytes;
            Expect(Reason::OutOfBound, normalize(file), name);
            Check(file.bytes == original, "refused lookahead is not rewritten");
        };

        for (const auto& repair : repairs)
        {
            for (const int channel : {0, zRotation})
            {
                auto file     = MakeAnimatedModel(repair.words, repair.numframes, runOffset, channel);
                auto expected = file;
                expected.Write(runOffset + repair.spanOffset, repair.repairedSpan);
                Expect(Reason::OutOfBound, check(file), repair.name);
                Expect(Reason::OK, normalize(file), repair.name);
                Check(file.bytes == expected.bytes, repair.name);
                Expect(Reason::OK, check(file), repair.name);
            }
        }

        refuse({MakeSpan(1, maxSpanFrames), 30}, maxSpanFrames, "lookahead past a span with the largest count");
        refuse({MakeSpan(2, 4), 10}, 4, "last span with a sample outside the kept structure");
        refuse({firstSpan, 10, 20}, 4, "channel that ends before its sequence");
    }
}

void CheckStudioNormalization(IUtilAssetsIntegrity& api)
{
    using Reason                  = UtilAssetsIntegrityCheckReason;
    constexpr int firstSpanFrames = 2;
    constexpr int firstSpanWords  = 3;
    constexpr int maxSpanFrames   = 255;
    const auto    firstSpan       = MakeSpan(2, firstSpanFrames);
    const auto    lostCount       = MakeSpan(244, 0);
    const int     lostCountOffset = firstSpanWords * static_cast<int>(sizeof(std::int16_t));
    int           runOffset       = 0;

    for (const bool bIsSvEngine : {false, true})
    {
        const auto normalize = [&](StudioFixture& file) {
            return api.CheckAndNormalizeStudioModel(file.bytes.data(), file.bytes.size(), nullptr, bIsSvEngine);
        };
        const auto refuse = [&](const std::vector<std::int16_t>& words, int numframes, const char* name) {
            auto       file     = MakeAnimatedModel(words, numframes, runOffset);
            const auto original = file.bytes;
            Expect(Reason::OutOfBound, normalize(file), name);
            Check(file.bytes == original, "refused span is not rewritten");
        };

        auto       valid         = MakeAnimatedModel({firstSpan, 10, 20, firstSpan, 30, 40, 0, 0}, 4, runOffset);
        const auto validOriginal = valid.bytes;
        Expect(Reason::OK, normalize(valid), "valid model in a load copy");
        Check(valid.bytes == validOriginal, "valid model is not rewritten");

        //Opposing Force's scientist.mdl: the last of a channel's spans has a frame count of zero.
        for (const int remaining : {1, 2, maxSpanFrames})
        {
            auto file     = MakeAnimatedModel({firstSpan, 10, 20, lostCount, 30, 40, 50}, firstSpanFrames + remaining, runOffset);
            auto expected = file;
            expected.Write(runOffset + lostCountOffset, MakeSpan(1, remaining));
            Expect(Reason::OutOfBound, api.CheckStudioModel(file.bytes.data(), file.bytes.size(), nullptr, bIsSvEngine), "read-only check refuses a lost frame count");
            Expect(Reason::OK, normalize(file), "lost frame count of a last span");
            Check(file.bytes == expected.bytes, "last span holds its first sample");
            Expect(Reason::OK, api.CheckStudioModel(file.bytes.data(), file.bytes.size(), nullptr, bIsSvEngine), "repaired copy passes the read-only check");
        }

        refuse({firstSpan, 10, 20, lostCount, 30, 40, 50}, firstSpanFrames + maxSpanFrames + 1, "more frames than one span holds");
        refuse({lostCount, 10, 20, 30}, firstSpanFrames, "lost frame count of a first span");
        refuse({firstSpan, 10, 20, MakeSpan(0, 0), 30, 40, 50}, 4, "last span without samples and frames");
        refuse({firstSpan, 10, 20, MakeSpan(3, 2), 30, 40, 50}, 4, "last span with more samples than frames");

        auto truncated = MakeAnimatedModel({firstSpan, 10, 20, lostCount}, 4, runOffset);
        Expect(Reason::OutOfBound, normalize(truncated), "held sample outside the kept structure");

        //The lost count is also vertex 1 of a triangle, which is checked before the repair.
        StudioFixture shared;
        const auto    body         = shared.Read<mstudiobodyparts_t>(shared.header.bodypartindex);
        const auto    model        = shared.Read<mstudiomodel_t>(body.modelindex);
        const auto    mesh         = shared.Read<mstudiomesh_t>(model.meshindex);
        constexpr int textureSWord = 3;
        const int     sharedRun    = mesh.triindex + textureSWord * static_cast<int>(sizeof(std::int16_t));
        auto          sequence     = shared.Read<mstudioseqdesc_t>(shared.header.seqindex);
        mstudioanim_t animation{};
        sequence.numframes  = 4;
        animation.offset[0] = static_cast<unsigned short>(sharedRun - sequence.animindex);
        shared.Write(sharedRun, MakeSpan(1, 2));
        shared.Write(shared.header.seqindex, sequence);
        shared.Write(sequence.animindex, animation);
        Expect(Reason::OutOfBound, normalize(shared), "repair that damages a triangle");
    }

    UtilAssetsIntegrityCheckResult_StudioModel result;
    Expect(Reason::SizeTooSmall, api.CheckAndNormalizeStudioModel(nullptr, 0, &result, false), "empty load copy");
    Check(result.ReasonStr[0] != 0, "empty load copy diagnostic");
}

void CheckSequenceGroups(HMODULE library, IUtilAssetsIntegrity& api)
{
    using Reason = UtilAssetsIntegrityCheckReason;
    //The contextual check is an interface method; no separate exported symbol exists.
    Check(GetProcAddress(library, "UtilAssetsIntegrity_CheckStudioSequenceGroup") == nullptr, "no standalone sequence group export");
    const auto checkGroup = [&api](const void* model, size_t modelBytes, int groupIndex, const void* group, size_t groupBytes, UtilAssetsIntegrityCheckResult_StudioModel* result) {
        return api.CheckStudioSequenceGroup(model, modelBytes, groupIndex, group, groupBytes, result);
    };
    auto model                 = StudioFixture{};
    model.header.numseqgroups  = 2;
    model.header.seqgroupindex = model.AppendStructure(std::array<mstudioseqgroup_t, 2>{});
    auto seq                   = model.Read<mstudioseqdesc_t>(model.header.seqindex);
    seq.seqgroup               = 1;
    seq.animindex              = sizeof(studioseqhdr_t);
    model.Write(model.header.seqindex, seq);
    model.Finish();
    Expect(Reason::OK, api.CheckStudioModel(model.bytes.data(), model.bytes.size(), nullptr), "main model with external group");
    studioseqhdr_t header{};
    std::memcpy(&header.id, "IDSQ", 4);
    header.version = 10;
    header.length  = sizeof(header) + sizeof(mstudioanim_t);
    std::vector<std::uint8_t> group(header.length);
    std::memcpy(group.data(), &header, sizeof(header));
    Expect(Reason::OK, checkGroup(model.bytes.data(), model.header.texturedataindex, 1, group.data(), group.size(), nullptr), "constant external animation with cached main header");
    seq.numblends = 2;
    model.Write(model.header.seqindex, seq);
    Check(checkGroup(model.bytes.data(), model.header.texturedataindex, 1, group.data(), group.size(), nullptr) != Reason::OK, "all external animation blends checked");
    seq.numblends = 1;
    model.Write(model.header.seqindex, seq);

    const std::array<std::int16_t, 3> run{static_cast<std::int16_t>((3 << 8) | 2), 10, 20};
    const size_t                      runOffset = group.size();
    group.resize(group.size() + sizeof(run));
    std::memcpy(group.data() + runOffset, run.data(), sizeof(run));
    header.length = static_cast<int>(group.size());
    std::memcpy(group.data(), &header, sizeof(header));
    mstudioanim_t anim{};
    anim.offset[0] = sizeof(anim);
    std::memcpy(group.data() + seq.animindex, &anim, sizeof(anim));
    Expect(Reason::OK, checkGroup(model.bytes.data(), model.header.texturedataindex, 1, group.data(), group.size(), nullptr), "valid position RLE channel");
    group[runOffset] = group[runOffset + 1] = 0;
    Check(checkGroup(model.bytes.data(), model.header.texturedataindex, 1, group.data(), group.size(), nullptr) != Reason::OK, "zero-length RLE run");
    group[runOffset]     = 3;
    group[runOffset + 1] = 2;
    Check(checkGroup(model.bytes.data(), model.header.texturedataindex, 1, group.data(), group.size(), nullptr) != Reason::OK, "RLE valid exceeds total");

    //Stock group files end right after their last span, whose last frame reads the next sample with no weight: that
    //read lies in the tail callers keep after the group.
    const std::array<std::int16_t, 3> finalRun{static_cast<std::int16_t>((2 << 8) | 2), 10, 20};
    std::memcpy(group.data() + runOffset, finalRun.data(), sizeof(finalRun));
    Expect(Reason::OK, checkGroup(model.bytes.data(), model.header.texturedataindex, 1, group.data(), group.size(), nullptr), "last frame lookahead in the caller's tail");

    //A main model keeps no tail: the same span at the end of its kept structure is rejected, and accepted when it
    //covers more frames than the sequence, which reads nothing after it.
    auto       mainModel = StudioFixture{};
    const auto mainSeq   = mainModel.Read<mstudioseqdesc_t>(mainModel.header.seqindex);
    const auto mainRun   = mainModel.AppendStructure(finalRun);
    auto       mainAnim  = mainModel.Read<mstudioanim_t>(mainSeq.animindex);
    mainAnim.offset[0]   = static_cast<unsigned short>(mainRun - mainSeq.animindex);
    mainModel.Write(mainSeq.animindex, mainAnim);
    Check(api.CheckStudioModel(mainModel.bytes.data(), mainModel.bytes.size(), nullptr) != Reason::OK, "main model lookahead past its kept structure");
    mainModel.Write(mainRun, static_cast<std::int16_t>((3 << 8) | 2));
    Expect(Reason::OK, api.CheckStudioModel(mainModel.bytes.data(), mainModel.bytes.size(), nullptr), "main model span longer than its sequence");

    //SvEngine accepts up to 64 attachments.
    {
        const StudioFixture                valid{};
        auto                               manyAttachments = valid;
        std::array<mstudioattachment_t, 8> attachments{};
        manyAttachments.header.numattachments  = static_cast<int>(attachments.size());
        manyAttachments.header.attachmentindex = manyAttachments.AppendStructure(attachments);
        manyAttachments.Finish();
        Check(api.CheckStudioModel(manyAttachments.bytes.data(), manyAttachments.bytes.size(), nullptr, false) != Reason::OK, "8 attachments rejected in GoldSrc");
        Expect(Reason::OK, api.CheckStudioModel(manyAttachments.bytes.data(), manyAttachments.bytes.size(), nullptr, true), "8 attachments accepted in SvEngine");

        auto                                tooManyAttachments = valid;
        std::array<mstudioattachment_t, 65> overflowAttachments{};
        tooManyAttachments.header.numattachments  = static_cast<int>(overflowAttachments.size());
        tooManyAttachments.header.attachmentindex = tooManyAttachments.AppendStructure(overflowAttachments);
        tooManyAttachments.Finish();
        Check(api.CheckStudioModel(tooManyAttachments.bytes.data(), tooManyAttachments.bytes.size(), nullptr, true) != Reason::OK, "65 attachments rejected in SvEngine");
    }
}

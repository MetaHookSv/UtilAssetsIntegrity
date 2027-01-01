#pragma once

#include <climits>
#include <limits>

//A complete single-face world, kept lump by lump so each case breaks one field. The layout follows the BSP version 30
//records independently of the validator.
struct BSPFixture
{
    enum Lump
    {
        Entities,
        Planes,
        Textures,
        Vertexes,
        Visibility,
        Nodes,
        TexInfos,
        Faces,
        Lighting,
        ClipNodes,
        Leafs,
        MarkSurfaces,
        Edges,
        SurfEdges,
        Models,
        LumpCount
    };

    struct Plane
    {
        float        normal[3];
        float        dist;
        std::int32_t type;
    };

    struct Miptex
    {
        char          name[16];
        std::uint32_t width, height;
        std::uint32_t offsets[4];
    };

    struct Node
    {
        std::int32_t  plane;
        std::int16_t  children[2];
        std::int16_t  mins[3], maxs[3];
        std::uint16_t firstFace, faceCount;
    };

    struct TexInfo
    {
        float        vecs[2][4];
        std::int32_t miptex, flags;
    };

    struct Face
    {
        std::int16_t plane, side;
        std::int32_t firstEdge;
        std::int16_t edgeCount, texInfo;
        std::uint8_t styles[4];
        std::int32_t lightOffset;
    };

    struct ClipNode
    {
        std::int32_t plane;
        std::int16_t children[2];
    };

    struct Leaf
    {
        std::int32_t  contents, visOffset;
        std::int16_t  mins[3], maxs[3];
        std::uint16_t firstMark, markCount;
        std::uint8_t  ambient[4];
    };

    struct Edge
    {
        std::uint16_t v[2];
    };

    struct Model
    {
        float        mins[3], maxs[3], origin[3];
        std::int32_t headNodes[4];
        std::int32_t visLeaves, firstFace, faceCount;
    };

    static_assert(sizeof(Plane) == 20 && sizeof(Miptex) == 40 && sizeof(Node) == 24 && sizeof(TexInfo) == 40, "BSP records");
    static_assert(sizeof(Face) == 20 && sizeof(ClipNode) == 8 && sizeof(Leaf) == 28 && sizeof(Model) == 64, "BSP records");

    static constexpr int    Version       = 30;
    static constexpr size_t HeaderBytes   = sizeof(std::int32_t) + LumpCount * 2 * sizeof(std::int32_t);
    static constexpr int    Side          = 16;
    static constexpr size_t MipBytes      = Side * Side * 85 / 64;
    static constexpr size_t PaletteColors = 256;
    static constexpr size_t PaletteBytes  = PaletteColors * 3;
    //2x2 luxels of one style: the face spans one 16 texel luxel on each axis.
    static constexpr size_t LightBytes = 2 * 2 * 3;

    //Miptex 0 starts after the count and its one offset.
    static constexpr size_t MiptexOffset = 2 * sizeof(std::int32_t);

    std::vector<std::uint8_t> lumps[LumpCount];

    template <class T> void Append(Lump lump, const T& value)
    {
        auto& bytes = lumps[lump];
        bytes.resize(bytes.size() + sizeof(value));
        std::memcpy(bytes.data() + bytes.size() - sizeof(value), &value, sizeof(value));
    }

    template <class T> T Get(Lump lump, size_t index = 0, size_t base = 0) const
    {
        T value{};
        std::memcpy(&value, lumps[lump].data() + base + index * sizeof(T), sizeof(value));
        return value;
    }

    template <class T> void Set(Lump lump, const T& value, size_t index = 0, size_t base = 0)
    {
        std::memcpy(lumps[lump].data() + base + index * sizeof(T), &value, sizeof(value));
    }

    BSPFixture()
    {
        const char entities[] = "{\n\"classname\" \"worldspawn\"\n}\n";
        lumps[Entities].assign(entities, entities + sizeof(entities));

        Append(Planes, Plane{{0, 0, 1}, 0, 2});

        Append(Textures, std::int32_t{1});
        Append(Textures, static_cast<std::int32_t>(MiptexOffset));
        Miptex miptex{"fixture", Side, Side, {sizeof(Miptex), sizeof(Miptex) + Side * Side, sizeof(Miptex) + Side * Side * 5 / 4, sizeof(Miptex) + Side * Side * 21 / 16}};
        Append(Textures, miptex);
        lumps[Textures].resize(lumps[Textures].size() + MipBytes);
        Append(Textures, static_cast<std::uint16_t>(PaletteColors));
        lumps[Textures].resize(lumps[Textures].size() + PaletteBytes);

        const float vertices[][3] = {{0, 0, 0}, {Side, 0, 0}, {0, Side, 0}};
        for (const auto& vertex : vertices)
            Append(Vertexes, vertex);

        Append(Visibility, std::uint8_t{1});

        Append(Nodes, Node{0, {-1, -2}, {0, 0, 0}, {Side, Side, 0}, 0, 1});
        Append(TexInfos, TexInfo{{{1, 0, 0, 0}, {0, 1, 0, 0}}, 0, 0});
        Append(Faces, Face{0, 0, 0, 3, 0, {0, 255, 255, 255}, 0});
        lumps[Lighting].resize(LightBytes);
        Append(ClipNodes, ClipNode{0, {-1, -2}});

        //Leaf 0 is the solid leaf; leaf 1 sees itself.
        Append(Leafs, Leaf{-2, -1, {}, {}, 0, 0, {}});
        Append(Leafs, Leaf{-1, 0, {0, 0, 0}, {Side, Side, 0}, 0, 1, {}});
        Append(MarkSurfaces, std::uint16_t{0});

        //Edge 0 is never used: negative surface edges walk an edge backwards.
        const Edge edges[] = {{{0, 0}}, {{0, 1}}, {{1, 2}}, {{2, 0}}};
        for (const auto& edge : edges)
            Append(Edges, edge);
        for (std::int32_t edge = 1; edge <= 3; ++edge)
            Append(SurfEdges, edge);

        Append(Models, Model{{0, 0, 0}, {Side, Side, 0}, {0, 0, 0}, {0, 0, 0, 0}, 1, 0, 1});
    }

    std::vector<std::uint8_t> Build(UtilAssetsIntegrityBSPLayout layout = UtilAssetsIntegrityBSPLayout::GoldSrc) const
    {
        std::vector<std::uint8_t> file(HeaderBytes);
        const std::int32_t        version = Version;
        std::memcpy(file.data(), &version, sizeof(version));

        for (int lump = 0; lump < LumpCount; ++lump)
        {
            //Blue Shift's table holds the planes in the entities entry and the entities in the planes entry.
            auto slot = lump;
            if (layout == UtilAssetsIntegrityBSPLayout::BlueShift && (lump == Entities || lump == Planes))
                slot = lump == Entities ? Planes : Entities;

            file.resize((file.size() + 3) & ~size_t(3));
            const std::int32_t entry[] = {static_cast<std::int32_t>(file.size()), static_cast<std::int32_t>(lumps[lump].size())};
            std::memcpy(file.data() + sizeof(version) + slot * sizeof(entry), entry, sizeof(entry));
            file.insert(file.end(), lumps[lump].begin(), lumps[lump].end());
        }

        return file;
    }
};

void CheckTriggers(IUtilAssetsIntegrity& api, bool sv)
{
    using F                                   = BSPFixture;
    using Reason                              = UtilAssetsIntegrityCheckReason;
    constexpr auto                     layout = UtilAssetsIntegrityBSPLayout::GoldSrc;
    UtilAssetsIntegrityCheckResult_BSP result;
    result.MaxLeafs = 2;

    const auto repair = [&](const F& fixture, const F& expected, const char* scenario) {
        auto file = fixture.Build();
        Expect(Reason::OutOfBound, api.CheckBSP(file.data(), file.size(), layout, &result, sv), "strict trigger validation");
        Check(file == fixture.Build(), "strict check preserves trigger data");
        Expect(Reason::OK, api.CheckAndNormalizeBSP(file.data(), file.size(), layout, &result, sv), scenario);
        Check(file == expected.Build(), "only invalid trigger fields change");
        Expect(Reason::OK, api.CheckBSP(file.data(), file.size(), layout, &result, sv), "recheck repaired trigger data");
    };
    const auto reject = [&](const F& fixture, const char* scenario) {
        auto file = fixture.Build();
        Expect(Reason::OutOfBound, api.CheckAndNormalizeBSP(file.data(), file.size(), layout, &result, sv), scenario);
        Check(file == fixture.Build(), "unrecognized trigger data remains untouched");
    };

    //An embedded trigger has all 256 RGB entries but an impossible count.
    F    palette;
    auto miptex = palette.Get<F::Miptex>(F::Textures, 0, F::MiptexOffset);
    std::memcpy(miptex.name, "aaatrigger", sizeof("aaatrigger"));
    palette.Set(F::Textures, miptex, 0, F::MiptexOffset);
    constexpr size_t count = F::MiptexOffset + sizeof(F::Miptex) + F::MipBytes;
    F                bad   = palette;
    bad.Set(F::Textures, std::uint16_t{37095}, 0, count);
    repair(bad, palette, "repair embedded trigger palette count");
    auto truncated = bad;
    truncated.lumps[F::Textures].pop_back();
    reject(truncated, "incomplete trigger RGB palette");
    auto unrelated = bad;
    unrelated.Set(F::Textures, "aaatrigger2", 0, F::MiptexOffset);
    reject(unrelated, "unrelated embedded texture");
    auto  shared   = bad;
    auto& textures = shared.lumps[F::Textures];
    textures.insert(textures.begin() + F::MiptexOffset, sizeof(std::int32_t), 0);
    constexpr std::int32_t sharedOffset = F::MiptexOffset + sizeof(std::int32_t);
    shared.Set(F::Textures, std::int32_t{2});
    shared.Set(F::Textures, sharedOffset, 1);
    shared.Set(F::Textures, sharedOffset, 2);
    reject(shared, "shared trigger texture record");
    auto             overlap    = bad.Build();
    constexpr size_t entryBytes = 2 * sizeof(std::int32_t);
    std::memcpy(overlap.data() + sizeof(std::int32_t) + F::Entities * entryBytes,
                overlap.data() + sizeof(std::int32_t) + F::Textures * entryBytes, entryBytes);
    const auto original = overlap;
    Expect(Reason::OutOfBound, api.CheckAndNormalizeBSP(overlap.data(), overlap.size(), layout, &result, sv), "overlapping texture lump");
    Check(original == overlap, "aliased palette remains untouched");

    //The WAD trigger has no TEX_SPECIAL flag. Keep its complete world lightmap.
    F trigger;
    trigger.Set(F::Textures, F::Miptex{"dv_aaatrigger", F::Side, F::Side, {}}, 0, F::MiptexOffset);
    auto model      = trigger.Get<F::Model>(F::Models);
    model.firstFace = 1;
    trigger.Append(F::Models, model);
    auto face        = trigger.Get<F::Face>(F::Faces);
    face.styles[1]   = 33;
    face.lightOffset = F::LightBytes;
    trigger.Append(F::Faces, face);
    trigger.lumps[F::Lighting].resize(2 * F::LightBytes);
    F expected       = trigger;
    face.lightOffset = -1;
    expected.Set(F::Faces, face, 1);
    repair(trigger, expected, "drop incomplete WAD trigger lightmap");
    bad = trigger;
    bad.Set(F::Textures, "dv_aaatrigger2", 0, F::MiptexOffset);
    reject(bad, "similar WAD name");
    bad = trigger;
    bad.lumps[F::Lighting].resize(F::LightBytes);
    reject(bad, "trigger offset outside lighting");
    bad = trigger;
    bad.lumps[F::Lighting].resize(F::LightBytes - 1);
    reject(bad, "world trigger lightmap");
    bad             = trigger;
    model.faceCount = 0;
    bad.Set(F::Models, model, 1);
    reject(bad, "trigger face outside the inline model");
    bad = trigger;
    std::memcpy(miptex.name, "dv_aaatrigger", sizeof("dv_aaatrigger"));
    bad.Set(F::Textures, miptex, 0, F::MiptexOffset);
    reject(bad, "embedded texture cannot qualify as a WAD trigger");
}

void CheckTriggerDimensions(IUtilAssetsIntegrity& api, bool sv)
{
    using F                                   = BSPFixture;
    using Reason                              = UtilAssetsIntegrityCheckReason;
    constexpr auto                     layout = UtilAssetsIntegrityBSPLayout::GoldSrc;
    UtilAssetsIntegrityCheckResult_BSP result;
    result.MaxLeafs = 2;

    const auto reject = [&](const F& fixture, const char* scenario) {
        auto file = fixture.Build();
        Check(Reason::OK != api.CheckAndNormalizeBSP(file.data(), file.size(), layout, &result, sv), scenario);
        Check(file == fixture.Build(), "unrecognized trigger dimensions remain untouched");
    };

    //Two embedded textures: the trigger comes first, as in sc_bunker-escape.
    constexpr size_t recordBytes   = sizeof(F::Miptex) + F::MipBytes + sizeof(std::uint16_t) + F::PaletteBytes;
    constexpr size_t triggerOffset = 3 * sizeof(std::int32_t);
    constexpr size_t otherOffset   = triggerOffset + recordBytes;
    constexpr size_t countOffset   = triggerOffset + sizeof(F::Miptex) + F::MipBytes;
    constexpr int    claimedSide   = 4 * F::Side;

    F          expected;
    const auto source = expected.lumps[F::Textures];
    auto&      lump   = expected.lumps[F::Textures];
    lump.assign(triggerOffset, 0);
    for (int i = 0; i < 2; ++i)
        lump.insert(lump.end(), source.begin() + F::MiptexOffset, source.end());
    expected.Set(F::Textures, std::int32_t{2});
    expected.Set(F::Textures, static_cast<std::int32_t>(triggerOffset), 1);
    expected.Set(F::Textures, static_cast<std::int32_t>(otherOffset), 2);
    auto trigger = expected.Get<F::Miptex>(F::Textures, 0, triggerOffset);
    std::memcpy(trigger.name, "aaatrigger", sizeof("aaatrigger"));
    expected.Set(F::Textures, trigger, 0, triggerOffset);

    F broken      = expected;
    trigger.width = trigger.height = claimedSide;
    broken.Set(F::Textures, trigger, 0, triggerOffset);

    auto file = broken.Build();
    Expect(Reason::OutOfBound, api.CheckBSP(file.data(), file.size(), layout, &result, sv), "strict trigger dimensions");
    Check(file == broken.Build(), "strict check preserves trigger dimensions");
    Expect(Reason::OK, api.CheckAndNormalizeBSP(file.data(), file.size(), layout, &result, sv), "repair trigger dimensions");
    Check(file == expected.Build(), "only the trigger dimensions change");
    Expect(Reason::OK, api.CheckBSP(file.data(), file.size(), layout, &result, sv), "recheck repaired trigger dimensions");

    F    bad     = broken;
    auto renamed = trigger;
    std::memcpy(renamed.name, "aaatrigger2", sizeof("aaatrigger2"));
    bad.Set(F::Textures, renamed, 0, triggerOffset);
    reject(bad, "dimensions of an unrelated texture");

    bad          = broken;
    auto shifted = trigger;
    ++shifted.offsets[3];
    bad.Set(F::Textures, shifted, 0, triggerOffset);
    reject(bad, "trigger mip offsets of another layout");

    bad = broken;
    bad.Set(F::Textures, static_cast<std::uint16_t>(F::PaletteColors - 1), 0, countOffset);
    reject(bad, "trigger without a full palette count");

    //The next record starts on the last palette byte.
    bad = broken;
    bad.lumps[F::Textures].erase(bad.lumps[F::Textures].begin() + otherOffset - 1);
    bad.Set(F::Textures, static_cast<std::int32_t>(otherOffset - 1), 2);
    reject(bad, "trigger palette shared with the next texture");

    bad = broken;
    bad.Set(F::Textures, static_cast<std::int32_t>(triggerOffset), 2);
    reject(bad, "shared trigger record");

    auto             overlap    = broken.Build();
    constexpr size_t entryBytes = 2 * sizeof(std::int32_t);
    std::memcpy(overlap.data() + sizeof(std::int32_t) + F::Entities * entryBytes,
                overlap.data() + sizeof(std::int32_t) + F::Textures * entryBytes, entryBytes);
    const auto original = overlap;
    Expect(Reason::OutOfBound, api.CheckAndNormalizeBSP(overlap.data(), overlap.size(), layout, &result, sv), "overlapping trigger dimensions");
    Check(original == overlap, "aliased trigger dimensions remain untouched");
}

void CheckUnusedEdge(IUtilAssetsIntegrity& api, bool sv)
{
    using F      = BSPFixture;
    using Reason = UtilAssetsIntegrityCheckReason;
    using Layout = UtilAssetsIntegrityBSPLayout;

    UtilAssetsIntegrityCheckResult_BSP result;
    result.MaxLeafs = 2;

    //Like sc_l4d_nomercy01, the last edge names the vertex count twice and no surface edge uses it.
    F          expected;
    const auto unused   = static_cast<std::int32_t>(expected.lumps[F::Edges].size() / sizeof(F::Edge));
    const auto vertices = static_cast<std::uint16_t>(expected.lumps[F::Vertexes].size() / sizeof(float[3]));
    F          broken   = expected;
    expected.Append(F::Edges, F::Edge{{0, 0}});
    broken.Append(F::Edges, F::Edge{{vertices, vertices}});

    for (auto layout : {Layout::GoldSrc, Layout::BlueShift})
    {
        auto file = broken.Build(layout);
        Expect(Reason::OutOfBound, api.CheckBSP(file.data(), file.size(), layout, &result, sv), "strict unused edge");
        Check(file == broken.Build(layout), "strict check preserves the unused edge");
        Expect(Reason::OK, api.CheckAndNormalizeBSP(file.data(), file.size(), layout, &result, sv), "clear unused edge");
        Check(file == expected.Build(layout), "only the unused edge changes");
        Expect(Reason::OK, api.CheckBSP(file.data(), file.size(), layout, &result, sv), "recheck cleared edge");
    }

    const auto reject = [&](const F& fixture, const char* scenario) {
        auto file = fixture.Build();
        Expect(Reason::OutOfBound, api.CheckAndNormalizeBSP(file.data(), file.size(), Layout::GoldSrc, &result, sv), scenario);
        Check(file == fixture.Build(), "other invalid edges remain untouched");
    };

    for (const auto reference : {unused, -unused})
    {
        F bad = broken;
        bad.Append(F::SurfEdges, reference);
        reject(bad, "referenced edge past the vertices");
    }

    F bad = broken;
    bad.Append(F::Edges, F::Edge{{0, 0}});
    reject(bad, "unused edge before the last one");

    auto             alias      = broken.Build();
    constexpr size_t entryBytes = 2 * sizeof(std::int32_t);
    std::memcpy(alias.data() + sizeof(std::int32_t) + F::Entities * entryBytes,
                alias.data() + sizeof(std::int32_t) + F::Edges * entryBytes, entryBytes);
    const auto original = alias;
    Expect(Reason::OutOfBound, api.CheckAndNormalizeBSP(alias.data(), alias.size(), Layout::GoldSrc, &result, sv), "overlapping edge lump");
    Check(original == alias, "aliased edges remain untouched");
}

void CheckEmptyNodeFaces(IUtilAssetsIntegrity& api, bool sv)
{
    using F      = BSPFixture;
    using Reason = UtilAssetsIntegrityCheckReason;
    using Layout = UtilAssetsIntegrityBSPLayout;

    UtilAssetsIntegrityCheckResult_BSP result;
    result.MaxLeafs = 2;

    F          expected;
    const auto faces = static_cast<std::uint16_t>(expected.lumps[F::Faces].size() / sizeof(F::Face));
    auto       root  = expected.Get<F::Node>(F::Nodes);
    root.faceCount   = 0;
    root.children[0] = 1;
    expected.Set(F::Nodes, root);
    //An empty range at the end of the lump is already valid and must stay unchanged.
    expected.Append(F::Nodes, F::Node{0, {-1, -2}, {}, {}, faces, 0});

    F broken       = expected;
    root.firstFace = faces + 1;
    broken.Set(F::Nodes, root);
    for (auto layout : {Layout::GoldSrc, Layout::BlueShift})
    {
        auto file = broken.Build(layout);
        Expect(Reason::OutOfBound, api.CheckBSP(file.data(), file.size(), layout, &result, sv), "strict empty node face range");
        Check(file == broken.Build(layout), "strict check preserves the empty node");
        Expect(Reason::OK, api.CheckAndNormalizeBSP(file.data(), file.size(), layout, &result, sv), "clear unused node face offset");
        Check(file == expected.Build(layout), "only the out-of-range empty node offset changes");
        Expect(Reason::OK, api.CheckBSP(file.data(), file.size(), layout, &result, sv), "recheck cleared node face offset");
    }

    auto             alias      = broken.Build();
    constexpr size_t entryBytes = 2 * sizeof(std::int32_t);
    std::memcpy(alias.data() + sizeof(std::int32_t) + F::Entities * entryBytes,
                alias.data() + sizeof(std::int32_t) + F::Nodes * entryBytes, entryBytes);
    const auto original = alias;
    Expect(Reason::OutOfBound, api.CheckAndNormalizeBSP(alias.data(), alias.size(), Layout::GoldSrc, &result, sv), "overlapping node lump");
    Check(original == alias, "aliased nodes remain untouched");

    root.faceCount = 1;
    broken.Set(F::Nodes, root);
    auto file = broken.Build();
    Expect(Reason::OutOfBound, api.CheckAndNormalizeBSP(file.data(), file.size(), Layout::GoldSrc, &result, sv), "nonempty node past the faces");
    Check(file == broken.Build(), "invalid nonempty node remains untouched");
}

void CheckUnusedLeafVisibility(IUtilAssetsIntegrity& api)
{
    using F      = BSPFixture;
    using Reason = UtilAssetsIntegrityCheckReason;
    using Layout = UtilAssetsIntegrityBSPLayout;

    //The world uses leaves 0 and 1. Both leaves of the inline model point just past the last row.
    F    f;
    auto model         = f.Get<F::Model>(F::Models);
    model.headNodes[0] = 1;
    model.visLeaves    = 2;
    f.Append(F::Models, model);
    f.Append(F::Nodes, F::Node{0, {-3, -4}, {}, {}, 0, 1});
    auto leaf      = f.Get<F::Leaf>(F::Leafs, 1);
    leaf.visOffset = static_cast<std::int32_t>(f.lumps[F::Visibility].size());
    f.Append(F::Leafs, leaf);
    f.Append(F::Leafs, leaf);

    F    expected    = f;
    auto absent      = leaf;
    absent.visOffset = -1;
    expected.Set(F::Leafs, absent, 2);
    expected.Set(F::Leafs, absent, 3);

    UtilAssetsIntegrityCheckResult_BSP result;
    result.MaxLeafs = 4;
    for (bool sv : {false, true})
    {
        for (auto layout : {Layout::GoldSrc, Layout::BlueShift})
        {
            auto file = f.Build(layout);
            Expect(Reason::OutOfBound, api.CheckBSP(file.data(), file.size(), layout, &result, sv), "strict unused leaf visibility");
            Check(file == f.Build(layout), "strict check preserves leaf offsets");
            Expect(Reason::OK, api.CheckAndNormalizeBSP(file.data(), file.size(), layout, &result, sv), "load unused leaf visibility");
            Check(file == expected.Build(layout), "only unused end offsets change");
            Expect(Reason::OK, api.CheckBSP(file.data(), file.size(), layout, &result, sv), "recheck normalized visibility");
        }

        const auto reject = [&](const F& fixture, const char* scenario) {
            auto file = fixture.Build();
            Expect(Reason::OutOfBound, api.CheckAndNormalizeBSP(file.data(), file.size(), Layout::GoldSrc, &result, sv), scenario);
        };

        F    bad        = f;
        auto world      = bad.Get<F::Model>(F::Models);
        world.visLeaves = 2;
        bad.Set(F::Models, world);
        reject(bad, "world row included in the visible leaf count");

        bad              = f;
        auto root        = bad.Get<F::Node>(F::Nodes);
        root.children[0] = 1;
        bad.Set(F::Nodes, root);
        reject(bad, "drawing tree reaches a leaf beyond the visible leaf count");
        bad                = f;
        world              = f.Get<F::Model>(F::Models);
        world.headNodes[0] = 1;
        bad.Set(F::Models, world);
        reject(bad, "world head outside the tree rooted at node zero");

        bad          = f;
        auto invalid = leaf;
        ++invalid.visOffset;
        bad.Set(F::Leafs, invalid, 2);
        reject(bad, "unused visibility offset beyond the end");
        bad = f;
        bad.lumps[F::Visibility].push_back(0);
        reject(bad, "truncated zero run in an inline leaf");

        auto             alias      = f.Build();
        constexpr size_t entryBytes = 2 * sizeof(std::int32_t);
        std::memcpy(alias.data() + sizeof(std::int32_t) + F::Entities * entryBytes,
                    alias.data() + sizeof(std::int32_t) + F::Leafs * entryBytes, entryBytes);
        const auto original = alias;
        Expect(Reason::OutOfBound, api.CheckAndNormalizeBSP(alias.data(), alias.size(), Layout::GoldSrc, &result, sv), "overlapping leaf lump");
        Check(original == alias, "aliased leaves remain untouched");
    }
}

void CheckBSPLoading(IUtilAssetsIntegrity& api)
{
    for (bool sv : {false, true})
    {
        CheckTriggers(api, sv);
        CheckTriggerDimensions(api, sv);
        CheckUnusedEdge(api, sv);
        CheckEmptyNodeFaces(api, sv);
    }

    CheckUnusedLeafVisibility(api);

    using F      = BSPFixture;
    using Reason = UtilAssetsIntegrityCheckReason;
    using Layout = UtilAssetsIntegrityBSPLayout;

    UtilAssetsIntegrityCheckResult_BSP result;
    result.MaxLeafs = 2;
    F    f;
    auto texInfo  = f.Get<F::TexInfo>(F::TexInfos);
    texInfo.flags = 1;
    f.Set(F::TexInfos, texInfo);
    F::Miptex wad{"fixture", F::Side, F::Side, {}};
    f.Set(F::Textures, wad, 0, F::MiptexOffset);

    //Keep one complete lightmap, followed by two special faces with a single RGB placeholder each.
    auto face = f.Get<F::Face>(F::Faces);
    for (int i = 0; i < 2; ++i)
    {
        face.lightOffset = static_cast<std::int32_t>(f.lumps[F::Lighting].size());
        f.Append(F::Faces, face);
        f.lumps[F::Lighting].insert(f.lumps[F::Lighting].end(), 3, 255);
    }
    F normalized     = f;
    face.lightOffset = -1;
    normalized.Set(F::Faces, face, 1);
    normalized.Set(F::Faces, face, 2);

    for (bool sv : {false, true})
    {
        auto file = f.Build();
        Expect(Reason::OutOfBound, api.CheckBSP(file.data(), file.size(), Layout::GoldSrc, &result, sv), "strict WAD lightmaps");
        Expect(Reason::OK, api.CheckAndNormalizeBSP(file.data(), file.size(), Layout::GoldSrc, &result, sv), "load WAD placeholders");
        Check(file == normalized.Build(), "only incomplete WAD light offsets change");
        Expect(Reason::OK, api.CheckBSP(file.data(), file.size(), Layout::GoldSrc, &result, sv), "normalized BSP passes strict validation");
    }

    const auto reject = [&](const F& fixture, const char* scenario) {
        auto file = fixture.Build();
        Expect(Reason::OutOfBound, api.CheckAndNormalizeBSP(file.data(), file.size(), Layout::GoldSrc, &result, true), scenario);
    };

    //An otherwise unused entity lump must not alias a field the loader rewrites.
    auto             alias      = f.Build();
    constexpr size_t entryBytes = 2 * sizeof(std::int32_t);
    std::memcpy(alias.data() + sizeof(std::int32_t) + F::Entities * entryBytes,
                alias.data() + sizeof(std::int32_t) + F::Faces * entryBytes, entryBytes);
    const auto original = alias;
    Expect(Reason::OutOfBound, api.CheckAndNormalizeBSP(alias.data(), alias.size(), Layout::GoldSrc, &result, true), "overlapping WAD face lump");
    Check(original == alias, "aliased faces remain untouched");

    F bad            = f;
    face.lightOffset = -2;
    bad.Set(F::Faces, face, 1);
    reject(bad, "negative WAD light offset");
    bad = f;
    bad.Set(F::MarkSurfaces, std::uint16_t{3});
    reject(bad, "normalization still checks later lumps");
    bad           = f;
    texInfo.flags = 0;
    bad.Set(F::TexInfos, texInfo);
    reject(bad, "truncated ordinary WAD lightmap");
    bad = f;
    bad.Set(F::Textures, std::int32_t{-1}, 1);
    reject(bad, "missing miptex cannot establish a special WAD face");
    for (const char* name : {"!fixture", "Waterfall", "LASER"})
    {
        F::Miptex turbulent{};
        std::memcpy(turbulent.name, name, std::strlen(name));
        turbulent.width = turbulent.height = F::Side;
        bad                                = f;
        bad.Set(F::Textures, turbulent, 0, F::MiptexOffset);
        reject(bad, "truncated turbulent WAD lightmap");
    }
}

void CheckBSPs(IUtilAssetsIntegrity& api)
{
    using Reason = UtilAssetsIntegrityCheckReason;
    using Layout = UtilAssetsIntegrityBSPLayout;
    using F      = BSPFixture;

    UtilAssetsIntegrityCheckResult_BSP result;
    result.MaxLeafs = 2;

    const auto check = [&](const std::vector<std::uint8_t>& file, Layout layout = Layout::GoldSrc) {
        return api.CheckBSP(file.data(), file.size(), layout, &result);
    };
    const auto expect = [&](Reason expected, const F& fixture, const char* scenario) {
        Expect(expected, check(fixture.Build()), scenario);
    };

    const F valid;
    expect(Reason::OK, valid, "BSP fixture");
    Check(result.ReasonStr[0] == '\0', "BSP fixture diagnostic is empty");
    const auto file = valid.Build();
    Expect(Reason::OK, api.CheckBSP(file.data(), file.size(), Layout::GoldSrc, nullptr), "BSP without result");

    //Header and lump table.
    Expect(Reason::SizeTooSmall, api.CheckBSP(nullptr, 0, Layout::GoldSrc, &result), "empty BSP");
    Check(result.ReasonStr[0] != '\0', "empty BSP diagnostic");
    Expect(Reason::SizeTooSmall, api.CheckBSP(file.data(), F::HeaderBytes - 1, Layout::GoldSrc, &result), "truncated BSP header");
    Expect(Reason::InvalidFormat, check(file, static_cast<Layout>(2)), "unknown BSP layout");
    {
        auto bytes = file;
        bytes[0]   = 29;
        Expect(Reason::VersionMismatch, check(bytes), "BSP version 29");
    }
    {
        //The models are the last lump: one more byte runs past the file.
        auto               bytes  = file;
        const auto         entry  = sizeof(std::int32_t) + F::Models * 2 * sizeof(std::int32_t);
        const std::int32_t longer = static_cast<std::int32_t>(valid.lumps[F::Models].size() + 1);
        std::memcpy(bytes.data() + entry + sizeof(std::int32_t), &longer, sizeof(longer));
        Expect(Reason::OutOfBound, check(bytes), "BSP lump past file end");
        const std::int32_t negative = -1;
        std::memcpy(bytes.data() + entry, &negative, sizeof(negative));
        Expect(Reason::OutOfBound, check(bytes), "BSP negative lump offset");
    }
    {
        F f;
        f.lumps[F::Planes].push_back(0);
        expect(Reason::InvalidFormat, f, "BSP partial plane record");
    }
    {
        F f;
        f.lumps[F::Models].clear();
        expect(Reason::InvalidFormat, f, "BSP without models");
    }

    //The caller's leaf capacity.
    result.MaxLeafs = 1;
    expect(Reason::SizeTooLarge, valid, "BSP leaf capacity");
    UtilAssetsIntegrityCheckResult_BSP defaults;
    Expect(Reason::SizeTooLarge, api.CheckBSP(file.data(), file.size(), Layout::GoldSrc, &defaults), "BSP zero leaf capacity");
    result.MaxLeafs = 2;

    {
        F f;
        //Condition Zero: Deleted Scenes ends its entities with a space; callers copy them with a terminator.
        f.lumps[F::Entities].back() = ' ';
        expect(Reason::OK, f, "BSP unterminated entities");
    }

    //Planes, vertices, edges and surface edges.
    {
        F    f;
        auto plane      = f.Get<F::Plane>(F::Planes);
        plane.normal[0] = std::numeric_limits<float>::quiet_NaN();
        f.Set(F::Planes, plane);
        expect(Reason::InvalidFormat, f, "BSP non-finite plane");
    }
    {
        F f;
        f.Set(F::Vertexes, std::numeric_limits<float>::infinity(), 4);
        expect(Reason::InvalidFormat, f, "BSP non-finite vertex");
    }
    {
        F f;
        f.Set(F::Edges, F::Edge{{0, 3}}, 1);
        expect(Reason::OutOfBound, f, "BSP edge vertex out of range");
    }
    {
        F f;
        f.Set(F::SurfEdges, std::int32_t{-4}, 1);
        expect(Reason::OutOfBound, f, "BSP backward surface edge out of range");
        f.Set(F::SurfEdges, std::int32_t{INT_MIN}, 1);
        expect(Reason::OutOfBound, f, "BSP surface edge INT_MIN");
    }

    //Texture lump.
    {
        F f;
        f.lumps[F::Textures].resize(2);
        expect(Reason::OutOfBound, f, "BSP truncated texture lump");
    }
    {
        F f;
        f.Set(F::Textures, std::int32_t{-1});
        expect(Reason::OutOfBound, f, "BSP negative miptex count");
        f.Set(F::Textures, std::int32_t{INT_MAX});
        expect(Reason::OutOfBound, f, "BSP miptex table past lump");
    }
    {
        F f;
        f.Set(F::Textures, static_cast<std::int32_t>(f.lumps[F::Textures].size() - sizeof(F::Miptex) + 1), 1);
        expect(Reason::OutOfBound, f, "BSP miptex past lump");
        f.Set(F::Textures, std::int32_t{-2}, 1);
        expect(Reason::OutOfBound, f, "BSP negative miptex offset");
        f.Set(F::Textures, std::int32_t{-1}, 1);
        expect(Reason::OK, f, "BSP absent miptex");
    }
    {
        F    f;
        auto miptex = f.Get<F::Miptex>(F::Textures, 0, F::MiptexOffset);
        std::memset(miptex.name, 'a', sizeof(miptex.name));
        f.Set(F::Textures, miptex, 0, F::MiptexOffset);
        expect(Reason::OutOfBound, f, "BSP unterminated miptex name");
    }
    {
        F    f;
        auto miptex  = f.Get<F::Miptex>(F::Textures, 0, F::MiptexOffset);
        miptex.width = 0;
        f.Set(F::Textures, miptex, 0, F::MiptexOffset);
        expect(Reason::InvalidFormat, f, "BSP zero miptex width");
        miptex.width = 32768;
        f.Set(F::Textures, miptex, 0, F::MiptexOffset);
        expect(Reason::InvalidFormat, f, "BSP oversized miptex");
        miptex.width = 24;
        f.Set(F::Textures, miptex, 0, F::MiptexOffset);
        expect(Reason::InvalidFormat, f, "BSP unaligned embedded miptex");
        //A WAD texture's pixels are not in the file.
        miptex.offsets[0] = 0;
        f.Set(F::Textures, miptex, 0, F::MiptexOffset);
        expect(Reason::OK, f, "BSP unaligned WAD miptex");
    }
    {
        F f;
        f.lumps[F::Textures].pop_back();
        expect(Reason::OutOfBound, f, "BSP miptex palette past lump");
    }
    {
        //The pixels and palette count of a 32x32 miptex no longer fit.
        F    f;
        auto miptex   = f.Get<F::Miptex>(F::Textures, 0, F::MiptexOffset);
        miptex.width  = 2 * F::Side;
        miptex.height = 2 * F::Side;
        f.Set(F::Textures, miptex, 0, F::MiptexOffset);
        expect(Reason::OutOfBound, f, "BSP miptex pixels past lump");
    }
    {
        const auto count = F::MiptexOffset + sizeof(F::Miptex) + F::MipBytes;
        F          f;
        f.Set(F::Textures, std::uint16_t{16}, 0, count);
        expect(Reason::OK, f, "BSP short palette count");
        f.lumps[F::Textures].pop_back();
        expect(Reason::OutOfBound, f, "BSP short palette count still reads 256 colors");
        f = F();
        f.Set(F::Textures, std::uint16_t{257}, 0, count);
        expect(Reason::OutOfBound, f, "BSP palette count past lump");
    }

    //Texture infos.
    {
        F    f;
        auto texInfo   = f.Get<F::TexInfo>(F::TexInfos);
        texInfo.miptex = 1;
        f.Set(F::TexInfos, texInfo);
        expect(Reason::OutOfBound, f, "BSP texinfo miptex out of range");
        texInfo.miptex = -1;
        f.Set(F::TexInfos, texInfo);
        expect(Reason::OutOfBound, f, "BSP negative texinfo miptex");
        //Without a texture lump every face is drawn with the missing texture.
        f.lumps[F::Textures].clear();
        expect(Reason::OK, f, "BSP texinfo without texture lump");
    }
    {
        F    f;
        auto texInfo       = f.Get<F::TexInfo>(F::TexInfos);
        texInfo.vecs[1][3] = std::numeric_limits<float>::infinity();
        f.Set(F::TexInfos, texInfo);
        expect(Reason::InvalidFormat, f, "BSP non-finite texture vector");
        texInfo.vecs[1][3] = 1e30f;
        f.Set(F::TexInfos, texInfo);
        expect(Reason::InvalidFormat, f, "BSP texture coordinate overflow");
    }

    //Faces.
    const auto face = [](F& f, void (*change)(F::Face&)) {
        auto value = f.Get<F::Face>(F::Faces);
        change(value);
        f.Set(F::Faces, value);
    };
    {
        F f;
        face(f, [](F::Face& value) { value.plane = 1; });
        expect(Reason::OutOfBound, f, "BSP face plane out of range");
        face(f, [](F::Face& value) { value.plane = -1; });
        expect(Reason::OutOfBound, f, "BSP negative face plane");
    }
    {
        F f;
        face(f, [](F::Face& value) { value.texInfo = 1; });
        expect(Reason::OutOfBound, f, "BSP face texinfo out of range");
    }
    {
        F f;
        face(f, [](F::Face& value) { value.edgeCount = 0; });
        expect(Reason::OutOfBound, f, "BSP face without edges");
        face(f, [](F::Face& value) { value.edgeCount = -1; });
        expect(Reason::OutOfBound, f, "BSP negative face edge count");
        face(f, [](F::Face& value) { value.edgeCount = 3, value.firstEdge = 1; });
        expect(Reason::OutOfBound, f, "BSP face edges past surface edges");
        face(f, [](F::Face& value) { value.firstEdge = INT_MAX; });
        expect(Reason::OutOfBound, f, "BSP face edge range overflow");
    }
    {
        F f;
        face(f, [](F::Face& value) { value.lightOffset = -2; });
        expect(Reason::OutOfBound, f, "BSP negative light offset");
        face(f, [](F::Face& value) { value.lightOffset = -1; });
        expect(Reason::OK, f, "BSP face without light samples");
    }
    {
        F f;
        face(f, [](F::Face& value) { value.lightOffset = F::LightBytes + 1; });
        expect(Reason::OutOfBound, f, "BSP active style with light offset past lighting");
        face(f, [](F::Face& value) { value.styles[0] = 255; });
        expect(Reason::OK, f, "BSP unused light offset past lighting");
        face(f, [](F::Face& value) { value.lightOffset = -2; });
        expect(Reason::OutOfBound, f, "BSP invalid negative light offset without styles");
    }
    {
        F f;
        f.lumps[F::Lighting].pop_back();
        expect(Reason::OutOfBound, f, "BSP light samples past lighting");
        f.lumps[F::Lighting].clear();
        expect(Reason::OK, f, "BSP unlit file with light offset 0");
        face(f, [](F::Face& value) { value.lightOffset = 3; });
        expect(Reason::OutOfBound, f, "BSP light offset without lighting");
    }
    {
        F f;
        face(f, [](F::Face& value) { value.styles[1] = 1; });
        expect(Reason::OutOfBound, f, "BSP second light style past lighting");
    }
    {
        //Texture coordinates up to 640 make the face 640 texels wide.
        F    f;
        auto texInfo       = f.Get<F::TexInfo>(F::TexInfos);
        texInfo.vecs[0][0] = 40;
        f.Set(F::TexInfos, texInfo);
        expect(Reason::InvalidFormat, f, "BSP surface extents over 512");
        //SvEngine allows surface extents up to 1024 when lightmap samples cover the face.
        f.lumps[F::Lighting].assign(41 * 2 * 3, 0);
        const auto svFile = f.Build();
        Expect(Reason::InvalidFormat, api.CheckBSP(svFile.data(), svFile.size(), Layout::GoldSrc, &result, false), "BSP surface extents 640 rejected in GoldSrc");
        Expect(Reason::OK, api.CheckBSP(svFile.data(), svFile.size(), Layout::GoldSrc, &result, true), "BSP surface extents 640 accepted in SvEngine");
        texInfo.vecs[0][0] = 65; // 1040 texels wide (> 1024)
        f.Set(F::TexInfos, texInfo);
        f.lumps[F::Lighting].assign(66 * 2 * 3, 0);
        const auto svTooLarge = f.Build();
        Expect(Reason::InvalidFormat, api.CheckBSP(svTooLarge.data(), svTooLarge.size(), Layout::GoldSrc, &result, true), "BSP surface extents over 1024 rejected in SvEngine");

        texInfo.vecs[0][0] = 40;
        texInfo.flags      = 1;
        f.Set(F::TexInfos, texInfo);
        expect(Reason::OK, f, "BSP large special surface has no lightmap");
    }
    {
        //SvEngine rounds projected texture coordinates to float before luxel alignment, just as GoldSrc does.
        //At +/-512 a sub-half-ULP double residual (2^-16) must not spill across a 16-texel boundary into 6x5 luxels.
        constexpr float  scale          = 4.0f;
        constexpr float  subUlpScale    = 1.0f / 1048576.0f; // 16 * 2^-20 = 2^-16 < half-ULP(512.0f) = 2^-15
        constexpr float  baseOffset     = 448.0f;
        constexpr size_t fiveByFiveData = 5 * 5 * 3;

        F    neg;
        auto negTexInfo       = neg.Get<F::TexInfo>(F::TexInfos);
        negTexInfo.vecs[0][0] = -(scale + subUlpScale);
        negTexInfo.vecs[0][3] = -baseOffset;
        negTexInfo.vecs[1][1] = scale;
        neg.Set(F::TexInfos, negTexInfo);
        neg.lumps[F::Lighting].assign(fiveByFiveData, 0);
        const auto negFile = neg.Build();
        Expect(Reason::OK, api.CheckBSP(negFile.data(), negFile.size(), Layout::GoldSrc, &result, true), "SvEngine negative boundary rounds to float for floor");
        neg.lumps[F::Lighting].pop_back();
        const auto negShort = neg.Build();
        Expect(Reason::OutOfBound, api.CheckBSP(negShort.data(), negShort.size(), Layout::GoldSrc, &result, true), "SvEngine truncated 5x5 lighting still rejected");

        F    pos;
        auto posTexInfo       = pos.Get<F::TexInfo>(F::TexInfos);
        posTexInfo.vecs[0][0] = scale + subUlpScale;
        posTexInfo.vecs[0][3] = baseOffset;
        posTexInfo.vecs[1][1] = scale;
        pos.Set(F::TexInfos, posTexInfo);
        pos.lumps[F::Lighting].assign(fiveByFiveData, 0);
        const auto posFile = pos.Build();
        Expect(Reason::OK, api.CheckBSP(posFile.data(), posFile.size(), Layout::GoldSrc, &result, true), "SvEngine positive boundary rounds to float for ceil");
        pos.lumps[F::Lighting].pop_back();
        const auto posShort = pos.Build();
        Expect(Reason::OutOfBound, api.CheckBSP(posShort.data(), posShort.size(), Layout::GoldSrc, &result, true), "SvEngine truncated positive 5x5 lighting still rejected");
    }
    {
        //An embedded texture loads, so a special face is drawn tiled and its light samples are never read.
        F    f;
        auto texInfo  = f.Get<F::TexInfo>(F::TexInfos);
        texInfo.flags = 1;
        f.Set(F::TexInfos, texInfo);
        f.lumps[F::Lighting].pop_back();
        expect(Reason::OK, f, "BSP small special surface with an embedded texture");

        //A WAD texture may be missing, which clears the face's flags, so its light samples can be read.
        auto miptex          = f.Get<F::Miptex>(F::Textures, 0, F::MiptexOffset);
        auto wadMiptex       = miptex;
        wadMiptex.offsets[0] = 0;
        f.Set(F::Textures, wadMiptex, 0, F::MiptexOffset);
        expect(Reason::OutOfBound, f, "BSP small special surface with a WAD texture");
        f.Set(F::Textures, miptex, 0, F::MiptexOffset);

        f.Set(F::Textures, std::int32_t{-1}, 1);
        expect(Reason::OutOfBound, f, "BSP small special surface with an absent miptex");
        f.Set(F::Textures, static_cast<std::int32_t>(F::MiptexOffset), 1);

        //Turbulent faces are not drawn tiled, even when special.
        const auto rename = [&](const char* name) {
            auto renamed = miptex;
            std::memset(renamed.name, 0, sizeof(renamed.name));
            std::memcpy(renamed.name, name, std::strlen(name));
            f.Set(F::Textures, renamed, 0, F::MiptexOffset);
        };
        rename("!fixture");
        expect(Reason::OutOfBound, f, "BSP small special surface with a turbulent texture");
        rename("WATERfixture");
        expect(Reason::OutOfBound, f, "BSP small special surface with a water texture");

        //Sky and scroll faces are drawn tiled without TEX_SPECIAL; the prefixes are case sensitive.
        texInfo.flags = 0;
        f.Set(F::TexInfos, texInfo);
        rename("skyfixture");
        expect(Reason::OK, f, "BSP sky surface has no lightmap");
        rename("scrollfixture");
        expect(Reason::OK, f, "BSP scroll surface has no lightmap");
        rename("SKYfixture");
        expect(Reason::OutOfBound, f, "BSP upper case sky prefix light samples");
    }

    //Mark surfaces are unsigned.
    {
        F f;
        f.Set(F::MarkSurfaces, std::uint16_t{1});
        expect(Reason::OutOfBound, f, "BSP mark surface out of range");
        f.Set(F::MarkSurfaces, std::uint16_t{0x8000});
        expect(Reason::OutOfBound, f, "BSP mark surface past signed range");
    }

    //Models.
    {
        F        f;
        F::Model marker{};
        marker.origin[2] = 9999.0f;
        marker.mins[0]   = std::numeric_limits<float>::quiet_NaN();
        f.Append(F::Models, marker);
        expect(Reason::OK, f, "BSP trailing marker with an opaque first word");
        marker.headNodes[1] = -1;
        f.Set(F::Models, marker, 1);
        expect(Reason::InvalidFormat, f, "BSP actual model still requires finite bounds");

        marker.headNodes[1] = 0;
        marker.mins[0]      = F::Side;
        f.Set(F::Models, marker, 1);
        f.Append(F::Models, f.Get<F::Model>(F::Models));
        expect(Reason::OK, f, "BSP marker before a model with faces");
        f.Append(F::Models, marker);
        expect(Reason::OK, f, "BSP markers on both sides of a model");

        auto withFaces      = marker;
        withFaces.faceCount = 1;
        f.Set(F::Models, withFaces, 1);
        expect(Reason::InvalidFormat, f, "BSP model with faces still requires ordered bounds");
        f.Set(F::Models, marker, 1);
        f.Set(F::Models, marker);
        expect(Reason::InvalidFormat, f, "BSP world model cannot be a marker");
    }
    const auto model = [](F& f, void (*change)(F::Model&)) {
        auto value = f.Get<F::Model>(F::Models);
        change(value);
        f.Set(F::Models, value);
    };
    {
        F f;
        model(f, [](F::Model& value) { value.headNodes[0] = 1; });
        expect(Reason::OutOfBound, f, "BSP model head node out of range");
        model(f, [](F::Model& value) { value.headNodes[0] = -1; });
        expect(Reason::OutOfBound, f, "BSP negative model head node");
    }
    {
        F        f;
        F::Model inlineModel{};
        inlineModel.headNodes[0] = -1;
        inlineModel.headNodes[2] = -2; // CONTENTS_SOLID
        inlineModel.headNodes[3] = -3; // CONTENTS_WATER
        f.Append(F::Models, inlineModel);
        expect(Reason::OK, f, "BSP empty drawing hull with independent clipping heads");
        inlineModel.faceCount = 1;
        f.Set(F::Models, inlineModel, 1);
        expect(Reason::OutOfBound, f, "BSP faces without a drawing tree");
        inlineModel.faceCount = 0;
        inlineModel.visLeaves = 1;
        f.Set(F::Models, inlineModel, 1);
        expect(Reason::OutOfBound, f, "BSP visible leaves without a drawing tree");
        inlineModel.visLeaves = 0;
        f.Set(F::Models, inlineModel);
        expect(Reason::OutOfBound, f, "BSP world without a drawing tree");
    }
    {
        F f;
        //The clipnode count is the head compilers give a model without clipping brushes.
        model(f, [](F::Model& value) { value.headNodes[1] = 1; });
        expect(Reason::OK, f, "BSP model clipping head at the clipnode count");
        model(f, [](F::Model& value) { value.headNodes[1] = 2; });
        expect(Reason::OutOfBound, f, "BSP model clipping head out of range");
        model(f, [](F::Model& value) { value.headNodes[1] = -1; });
        expect(Reason::OK, f, "BSP model with an empty hull");
    }
    {
        F f;
        model(f, [](F::Model& value) { value.visLeaves = 2; });
        expect(Reason::OutOfBound, f, "BSP model visible leaves out of range");
        model(f, [](F::Model& value) { value.visLeaves = -1; });
        expect(Reason::OutOfBound, f, "BSP negative model visible leaves");
    }
    {
        F f;
        model(f, [](F::Model& value) { value.firstFace = 1; });
        expect(Reason::OutOfBound, f, "BSP model faces out of range");
        model(f, [](F::Model& value) { value.firstFace = 0, value.faceCount = -1; });
        expect(Reason::OutOfBound, f, "BSP negative model face count");
    }
    {
        F f;
        model(f, [](F::Model& value) { value.origin[2] = std::numeric_limits<float>::quiet_NaN(); });
        expect(Reason::InvalidFormat, f, "BSP non-finite model origin");
        model(f, [](F::Model& value) { value.origin[2] = 0, value.mins[0] = F::Side + 1; });
        expect(Reason::InvalidFormat, f, "BSP inverted model bounds");
    }

    //Nodes.
    const auto node = [](F& f, void (*change)(F::Node&), size_t index = 0) {
        auto value = f.Get<F::Node>(F::Nodes, index);
        change(value);
        f.Set(F::Nodes, value, index);
    };
    {
        F f;
        node(f, [](F::Node& value) { value.plane = 1; });
        expect(Reason::OutOfBound, f, "BSP node plane out of range");
    }
    {
        F f;
        node(f, [](F::Node& value) { value.children[0] = 1; });
        expect(Reason::OutOfBound, f, "BSP node child out of range");
        node(f, [](F::Node& value) { value.children[0] = -3; });
        expect(Reason::OutOfBound, f, "BSP node leaf out of range");
    }
    {
        F f;
        node(f, [](F::Node& value) { value.faceCount = 2; });
        expect(Reason::OutOfBound, f, "BSP node faces out of range");
    }

    //Leaves and visibility rows; model 0's one visible leaf makes the rows one byte long.
    const auto leaf = [](F& f, void (*change)(F::Leaf&)) {
        auto value = f.Get<F::Leaf>(F::Leafs, 1);
        change(value);
        f.Set(F::Leafs, value, 1);
    };
    {
        F f;
        leaf(f, [](F::Leaf& value) { value.contents = 0; });
        expect(Reason::InvalidFormat, f, "BSP leaf with node contents");
    }
    {
        F f;
        leaf(f, [](F::Leaf& value) { value.firstMark = 1; });
        expect(Reason::OutOfBound, f, "BSP leaf mark surfaces out of range");
        leaf(f, [](F::Leaf& value) { value.firstMark = 0, value.markCount = 2; });
        expect(Reason::OutOfBound, f, "BSP leaf mark surface count out of range");
    }
    {
        F f;
        leaf(f, [](F::Leaf& value) { value.visOffset = 1; });
        expect(Reason::OutOfBound, f, "BSP visibility offset past lump");
        leaf(f, [](F::Leaf& value) { value.visOffset = -2; });
        expect(Reason::OutOfBound, f, "BSP negative visibility offset");
        leaf(f, [](F::Leaf& value) { value.visOffset = 0; });
        f.lumps[F::Visibility].clear();
        expect(Reason::OK, f, "BSP visibility offset 0 without visibility");
        leaf(f, [](F::Leaf& value) { value.visOffset = 1; });
        expect(Reason::OutOfBound, f, "BSP visibility offset without visibility");
    }
    {
        F f;
        f.lumps[F::Visibility] = {0, 1};
        expect(Reason::OK, f, "BSP visibility run filling its row");
        //Compiled rows are padded to 64 leaves: a run may end 8 bytes in, not 9.
        f.lumps[F::Visibility] = {0, 8};
        expect(Reason::OK, f, "BSP visibility run to the padded row");
        f.lumps[F::Visibility] = {0, 9};
        expect(Reason::OutOfBound, f, "BSP visibility run past the padded row");
        f.lumps[F::Visibility] = {0};
        expect(Reason::OutOfBound, f, "BSP truncated visibility run");
    }
    {
        //A row compiled for all 100 leaves is 13 bytes long.
        F f;
        for (int i = 2; i < 100; ++i)
            f.Append(F::Leafs, F::Leaf{-2, -1, {}, {}, 0, 0, {}});
        result.MaxLeafs        = 100;
        f.lumps[F::Visibility] = {0, 13};
        expect(Reason::OK, f, "BSP visibility run to the row of every leaf");
        f.lumps[F::Visibility] = {0, 14};
        expect(Reason::OutOfBound, f, "BSP visibility run past the row of every leaf");

        //Sven Co-op's opbt_7 pads the row of all leaves to a multiple of 64 leaves.
        constexpr std::uint8_t paddedBytes  = 16;
        constexpr size_t       paddedLeaves = paddedBytes * CHAR_BIT;
        f.lumps[F::Visibility]              = {0, paddedBytes};
        auto padded                         = f.Build();
        Expect(Reason::OutOfBound, api.CheckBSP(padded.data(), padded.size(), Layout::GoldSrc, &result, true), "SvEngine padded row exceeds caller capacity");
        result.MaxLeafs = paddedLeaves;
        expect(Reason::OutOfBound, f, "GoldSrc retains the unpadded all-leaf limit");
        Expect(Reason::OK, api.CheckBSP(padded.data(), padded.size(), Layout::GoldSrc, &result, true), "SvEngine padded row of all leaves");
        Expect(Reason::OK, api.CheckBSP(padded.data(), padded.size(), Layout::GoldSrc, nullptr, true), "SvEngine padded row without a capacity limit");
        Expect(Reason::OK, api.CheckAndNormalizeBSP(padded.data(), padded.size(), Layout::GoldSrc, &result, true), "SvEngine load copy with padded visibility");
        Check(padded == f.Build(), "loading preserves padded visibility");
        f.lumps[F::Visibility] = {0, paddedBytes + 1};
        const auto tooLong     = f.Build();
        Expect(Reason::OutOfBound, api.CheckBSP(tooLong.data(), tooLong.size(), Layout::GoldSrc, nullptr, true), "SvEngine run past the padded row of all leaves");
        f.lumps[F::Visibility] = {0};
        const auto truncated   = f.Build();
        Expect(Reason::OutOfBound, api.CheckBSP(truncated.data(), truncated.size(), Layout::GoldSrc, &result, true), "SvEngine truncated visibility run");
        result.MaxLeafs = 2;
    }
    {
        //An empty row still decodes once, within the row of every leaf.
        F f;
        model(f, [](F::Model& value) { value.visLeaves = 0; });
        f.lumps[F::Visibility] = {0, 0};
        expect(Reason::OK, f, "BSP empty visibility row");
        f.lumps[F::Visibility] = {0, 2};
        expect(Reason::OutOfBound, f, "BSP visibility run past an empty row");
    }

    //Clipnodes.
    const auto clipNode = [](F& f, void (*change)(F::ClipNode&)) {
        auto value = f.Get<F::ClipNode>(F::ClipNodes);
        change(value);
        f.Set(F::ClipNodes, value);
    };
    {
        F f;
        clipNode(f, [](F::ClipNode& value) { value.plane = 1; });
        expect(Reason::OutOfBound, f, "BSP clipnode plane out of range");
        clipNode(f, [](F::ClipNode& value) { value.plane = 0, value.children[1] = 1; });
        expect(Reason::OutOfBound, f, "BSP clipnode child out of range");
    }

    //Node graphs.
    {
        F f;
        node(f, [](F::Node& value) { value.children[1] = 0; });
        expect(Reason::InvalidFormat, f, "BSP node cycle");
    }
    {
        F f;
        clipNode(f, [](F::ClipNode& value) { value.children[1] = 0; });
        expect(Reason::InvalidFormat, f, "BSP clipnode cycle");
    }
    {
        //Node 0 reaches node 1 twice; clipnodes may share subtrees.
        F f;
        f.Append(F::Nodes, F::Node{0, {-1, -2}, {}, {}, 0, 0});
        node(f, [](F::Node& value) { value.children[0] = 1, value.children[1] = 1; });
        expect(Reason::InvalidFormat, f, "BSP shared drawing node");

        f = F();
        f.Append(F::ClipNodes, F::ClipNode{0, {-1, -2}});
        clipNode(f, [](F::ClipNode& value) { value.children[0] = 1, value.children[1] = 1; });
        expect(Reason::OK, f, "BSP shared clipnode");
    }
    {
        //A chain of nodes, each one level deeper.
        const auto chain = [](int depth) {
            F f;
            for (int i = 1; i < depth; ++i)
                f.Append(F::Nodes, F::Node{0, {-1, -2}, {}, {}, 0, 0});
            for (int i = 0; i + 1 < depth; ++i)
            {
                auto value        = f.Get<F::Node>(F::Nodes, i);
                value.children[0] = static_cast<std::int16_t>(i + 1);
                f.Set(F::Nodes, value, i);
            }
            return f;
        };
        constexpr int maxDepth = 1024;
        expect(Reason::OK, chain(maxDepth), "BSP node chain at the depth limit");
        expect(Reason::InvalidFormat, chain(maxDepth + 1), "BSP node chain past the depth limit");
    }

    //Blue Shift swaps the entities and planes entries.
    {
        Check(valid.lumps[F::Entities].size() % sizeof(F::Plane) != 0, "BSP fixture entities are not whole planes");
        const auto blueShift = valid.Build(Layout::BlueShift);
        Expect(Reason::OK, check(blueShift, Layout::BlueShift), "Blue Shift BSP");
        Expect(Reason::InvalidFormat, check(blueShift, Layout::GoldSrc), "Blue Shift BSP read as GoldSrc");
        Expect(Reason::InvalidFormat, check(file, Layout::BlueShift), "GoldSrc BSP read as Blue Shift");
    }
}

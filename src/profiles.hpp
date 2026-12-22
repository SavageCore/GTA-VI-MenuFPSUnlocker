#pragma once
#include <Windows.h>
#include <array>
#include <string_view>

namespace menu {
using Digest = std::array<BYTE, 32>;

consteval Digest parseDigest(const char (&hex)[65]) {
    constexpr std::string_view digits = "0123456789abcdef";
    Digest digest{};
    for (size_t i = 0; i < digest.size(); ++i) {
        const auto high = digits.find(hex[2 * i]);
        const auto low = digits.find(hex[2 * i + 1]);
        if (high >= 16 || low >= 16) throw "Invalid SHA-256 digest";
        digest[i] = static_cast<BYTE>(high * 16 + low);
    }
    return digest;
}

struct Runtime {
    const char* label;
    std::wstring_view exe;
    std::string_view build;
    DWORD stamp;
    DWORD imageSize;
    DWORD buildRva;
    DWORD tableRva;
    DWORD intervalRva;
    DWORD waitRva;
    DWORD statsRva;
    DWORD waitSize;
    Digest waitDigest;
};

// One entry per distinct Windows x64 runtime. Some forks share a generic
// "dev" ID or have no ID. Every entry requires its own wait function hash.
inline constexpr Runtime builds[] = {
    {"Tequila 0.5.0", L"tequila.exe", "TEQUILA-BUILD-ID:f3a254a1eba8-20261220054744;",
     1797745867, 0x3656000, 0x13d6cbf, 0x19a82e0, 0x47ddc0, 0x47e0d0, 0x480030, 0x1de4,
     parseDigest("759d31c428bf54fb740f0093387e2313ea6f7b8fc88cbdcacb76c2c92567247c")},
    {"Tequila 0.4.3", L"tequila.exe", "TEQUILA-BUILD-ID:7c09631b53d2-20261219032034;",
     1797650803, 0x333a000, 0x126c617, 0x17d9d40, 0x42c450, 0x42c760, 0x4308e0, 0x3e8a,
     parseDigest("98b45d4ec84670dfa9e8d89a7f7f8097b36e428d111ae0c111c0335cdbfef403")},
    {"Tequila 0.4.2", L"tequila.exe", "TEQUILA-BUILD-ID:e39ba54c36b7-20261219004614;",
     1797641504, 0x3336000, 0x126946f, 0x17d68e0, 0x42b420, 0x42b730, 0x42f8b0, 0x3e8a,
     parseDigest("51b273f074d96882fc522548db2b50031f7d3b49806caf2ce29f8f2abbfb46c9")},
    {"Tequila 0.4.1", L"tequila.exe", "TEQUILA-BUILD-ID:efb497301791-20261218232731;",
     1797636665, 0x3336000, 0x1269467, 0x17d68e0, 0x42b180, 0x42b490, 0x42f610, 0x3e8a,
     parseDigest("b9ba2c4e02c307eb5ed02a0ceeb73153a5f1c23c303447acc8d9e64aa347bb37")},
    {"Tequila 0.4.0", L"tequila.exe", "TEQUILA-BUILD-ID:16ffc3acaeee-20261218181506;",
     1797618129, 0x3335000, 0x1268477, 0x17d5908, 0x42c690, 0x42c9a0, 0x430b20, 0x3e8a,
     parseDigest("533de0abf7d93ce787225a99a6351cd0f5b2fa362b7773a449e94112936c7604")},
    {"Tequila 0.3.0-pre", L"tequila.exe", "TEQUILA-BUILD-ID:0.3.0-20261215;",
     1797368645, 0x464d000, 0xe16e8f, 0x11911a0, 0x3ba230, 0x3ba5e0, 0x3bcd00, 0x24af,
     parseDigest("b1381beb09caae4d4354a9ee10cc741e52b1236d04be4a041ce0db17b4ac7aa1")},
    {"Tequila 0.3.0", L"tequila.exe", "TEQUILA-BUILD-ID:9948c3aeb4d5-20261216220514;",
     1797459694, 0x2bfb000, 0xed27cf, 0x1281518, 0x3a03b0, 0x3a06c0, 0x3a3430, 0x2abc,
     parseDigest("8cf288649e02d8f1d7bdbd39dda5b09ec0eb18b046fc96517d2191cbe80f574b")},
    {"Tequila 0.2.0", L"tequila.exe", "TEQUILA-BUILD-ID:0.2.0-20261212;",
     1797085108, 0x435e000, 0xc3cb0f, 0xef8a60, 0x2d6060, 0x2d6280, 0x2d7aa0, 0x1715,
     parseDigest("65f0f40ab8b9ec686a015280beb5f9c72f5a50d7085a4726d9680f46a4bd0d56")},
    {"Tequila 0.1.0", L"tequila.exe", "TEQUILA-BUILD-ID:0.1.0-20261211;",
     1796996631, 0x4220000, 0xbbe527, 0xe76658, 0x2ac3d0, 0x2ac5f0, 0x2acf00, 0x852,
     parseDigest("0167f482ad3933045dfed8c2b7a6b20a7dd882e06a9298ba963c510a6abe12a5")},
    {"VODKA 0.8.1", L"vodka.exe", "VODKA-BUILD-ID:da4549a76632-20261219050901;",
     1797658153, 0x4d50000, 0x1191417, 0x1532e88, 0x4d6050, 0x4d64d0, 0x4db5c0, 0x48d8,
     parseDigest("3a81b23e0b3b16366be773adaa932d2e59ff2cd69fa29f0f6732290c9088ed10")},
    {"VODKA 0.8.0", L"vodka.exe", "VODKA-BUILD-ID:7fc1ea06e380-20261219040349;",
     1797653655, 0x4d50000, 0x119143f, 0x1532eb8, 0x4d6080, 0x4d6500, 0x4db5f0, 0x48d8,
     parseDigest("470d058628b7741810b64129808a895b248ee3e88fbf61d7de2da3c96e195144")},
    {"VODKA 0.7.7", L"vodka.exe", "VODKA-BUILD-ID:6a4f304a73eb-20261217013752;",
     1797472561, 0x4c31000, 0x10daebf, 0x146d498, 0xc40e40, 0x537800, 0x211020, 0x2acd,
     parseDigest("cdced9b18b59c93e2b3b8843c5d469e5e6719b0258ab1450c2d0be1dc82289f9")},
    {"VODKA 0.7.6", L"vodka.exe", "VODKA-BUILD-ID:0f331e0875b1-20261216010048;",
     1797383151, 0x4670000, 0xe213e7, 0x119a5e0, 0x3476a0, 0x3479f0, 0x349b70, 0x1f08,
     parseDigest("32d76c7e7c1dd0a8fda4811cc7c7178288eab590e8eef3e247ab373484f68a49")},
    {"VODKA 0.7.5", L"vodka.exe", "VODKA-BUILD-ID:926b76cb0a93-20261215054955;",
     1797314087, 0x4650000, 0xe0a2a7, 0x1182980, 0x394e60, 0x3951b0, 0x397380, 0x1f52,
     parseDigest("18c4b6059b6c34b910ca504ef3eba77b3c727e5d988201be8520cb21d1637c68")},
    {"VODKA 0.7.4", L"vodka.exe", "VODKA-BUILD-ID:fba7fab2a79d-20261215044756;",
     1797310493, 0x4650000, 0xe0a287, 0x1182928, 0x3946c0, 0x394a10, 0x396be0, 0x1f52,
     parseDigest("9840ef0f217da2d8936f39e704015800733897c6c75265bebf5d87e05613fb7d")},
    {"VODKA 0.7.3", L"vodka.exe", "VODKA-BUILD-ID:8ae22b02f19c-20261214171456;",
     1797269449, 0x460d000, 0xde3d17, 0x11597c0, 0x39eda0, 0x39f0f0, 0x3a10f0, 0x1d8f,
     parseDigest("3cfe7269214181bcfd9236155f741ea9cc1969f8d117ab79ab8c88baf7806768")},
    {"VODKA 0.7.2", L"vodka.exe", "VODKA-BUILD-ID:eeb86aeed707-20261214133316;",
     1797255571, 0x45dc000, 0xdbd64f, 0x112be68, 0x326340, 0x326690, 0x328690, 0x1d8c,
     parseDigest("f9bc1b23646f675c118df4f8ea80d70ff0e9bbdc1b1f4cea54748929c55ec039")},
    {"VODKA 0.7.1", L"vodka.exe", "VODKA-BUILD-ID:0585b4086b34-20261214002053;",
     1797207879, 0x4444000, 0xcc8f17, 0xfb75b8, 0x313350, 0x3136a0, 0x3153e0, 0x1b0a,
     parseDigest("b0bf1f13dbc62e1977af642eeac4afc5bc38da3f23968fc4ab87888790d89529")},
    {"VODKA 0.7.0", L"vodka.exe", "VODKA-BUILD-ID:ad61e45734ef-20261212201213;",
     1797106626, 0x43ca000, 0xc72c2f, 0xf4e1e0, 0x2ebab0, 0x2ebcd0, 0x2ece30, 0x105b,
     parseDigest("fff7558c82358a1f2b3ee51577e612edd58f7adecad78335a6e0a3fbb019c1c5")},
    {"VODKA 0.6.3", L"vodka.exe", "VODKA-BUILD-ID:b41937665944-20261212082020;",
     1797063917, 0x434f000, 0xc1d8af, 0xee7fd8, 0x2d5af0, 0x2d5d10, 0x2d6e70, 0x105b,
     parseDigest("3ad548d682d5373265f909728b20c026a3d0752784e7813a29192e6209146227")},
    {"VODKA 0.6.2", L"vodka.exe", "VODKA-BUILD-ID:bc10254c728f-20261212071223;",
     1797059672, 0x434f000, 0xc1d8af, 0xee7fd8, 0x2d5b00, 0x2d5d20, 0x2d6e80, 0x105b,
     parseDigest("11fdd766040ae69628f6e819768707216434b2727d8bbe51f5d50a59eeb32675")},
    {"VODKA 0.6.1", L"vodka.exe", "VODKA-BUILD-ID:a3afc7a9efc4-20261212031009;",
     1797045253, 0x4295000, 0xc0776f, 0xed1108, 0x2d1810, 0x2d1a30, 0x2d2b90, 0x105b,
     parseDigest("1dd886c311478dbb538a668f980b2144d5c253688cd7f6fdb892826f17c98929")},
    {"VODKA 0.6.0", L"vodka.exe", "VODKA-BUILD-ID:88d765f72692-20261211220843;",
     1797027118, 0x4279000, 0xbf474f, 0xebb400, 0x2c5ef0, 0x2c6110, 0x2c7270, 0x105b,
     parseDigest("85a5856beef57514270ed1e78b994d24330070c9f5c20540290776fd3146d628")},
    {"GRAPPA 1.0.0", L"grappa-core.exe", "VODKA-BUILD-ID:dev;",
     1797544452, 0x49cf000, 0xe9b317, 0x1251a38, 0x414460, 0x4147b0, 0x417550, 0x2aec,
     parseDigest("be90261b32dd5c458261563ddd473edaed0e45854125c139e0809e5cc926c8ea")},
    {"VODKA GTX10 0.7.5-gtx10.1", L"vodka.exe", "VODKA-BUILD-ID:dev;",
     1797367032, 0x46a6000, 0xe31397, 0x11cb498, 0x3a8340, 0x3a8690, 0x3aa860, 0x1f52,
     parseDigest("252cb018fc0da36bf3feaf60eaaab4686aa5d5c24d63c0f74e2110b03b153b46")},
    {"VODKA GTX10 0.7.3-gtx10.1", L"vodka.exe", "VODKA-BUILD-ID:dev;",
     1797278531, 0x469b000, 0x12b6d37, 0x11d3058, 0x4da360, 0x4dab50, 0x503bb0, 0x1904,
     parseDigest("8a4dc2b1ea15ef7fe8183d7894c959378606ca5dd0761905a71282c6308b139d")},
    {"VODKA GTX10 0.7.1-gtx10.1", L"vodka.exe", "VODKA-BUILD-ID:dev;",
     1797252770, 0x44d1000, 0x1103c07, 0x100c440, 0x477620, 0x477e10, 0x2d95b0, 0x1b29,
     parseDigest("567d4bd4df364c25db6de5e4f7fbb8253026f51c6d5dff7e0437b96de9a4f429")},
    {"VODKA GTX10 0.7.0-gtx10.1", L"vodka.exe", "VODKA-BUILD-ID:dev;",
     1797172250, 0x444e000, 0x108e70e, 0xcf8cf0, 0x3fe0e0, 0x3fe740, 0x23b870, 0x1056,
     parseDigest("c846288899ff4392bd737f31934fd02374aa0e92bcf28db3e2ac7eaef01223ff")},
    {"VODKA GTX10 0.6.3-gtx10.1", L"vodka.exe", "VODKA-BUILD-ID:dev;",
     1797074551, 0x43b8000, 0xc5e122, 0xf5e8c8, 0x2d9630, 0x2d9bc0, 0x577590, 0x1af6,
     parseDigest("f7ff6abfdc1d15b45c0cc41417ab43b4e892c3fe745749d8972021bc23542b38")},
    {"VODKA GTX10 0.6.0-gtx10.1", L"vodka.exe", "VODKA-BUILD-ID:dev;",
     1797035192, 0x42e7000, 0xfe50df, 0xf0fdf0, 0x4f8120, 0x4f8780, 0x474ea0, 0x1af9,
     parseDigest("47c0fb35f2c06bb1c6cc1a431913ddf903ae213573bd1d8edcd73a5af62ff0db")},
    {"VODKA GTX10 0.5.5-gtx10.3", L"vodka.exe", "VODKA-BUILD-ID:dev;",
     1797023374, 0x4370000, 0x103f56f, 0xc98658, 0x2ccf00, 0x2cd5c0, 0x2525a0, 0x61c,
     parseDigest("13906770977007f2847b3cd4d768225e11650053a92fae1c62663c8341df7fc0")},
    {"VODKA GTX10 0.5.5-gtx10.2", L"vodka.exe", "VODKA-BUILD-ID:dev;",
     1796997839, 0x4361000, 0x1030fcf, 0xf25b18, 0x30ce90, 0x30d550, 0x30ce80, 0x62c,
     parseDigest("a0f4f00eb19cf1960ed89fe05a4368671f3ce9eda52b4614cfd5ae076ad316b4")},
    {"SandyPascal 1.0.0 / 1.0.1", L"vodka.exe", "VODKA-BUILD-ID:dev;",
     1797587405, 0x4490000, 0xcba0ce, 0xfa6e38, 0x396f60, 0x397190, 0x398540, 0x12a4,
     parseDigest("f874e2990608b12bad1fe6d1e63cec948ece99540a8f71d78bc66fc60aa112e1")},
    {"VODKA RDNA 1.4.2-pre.4", L"vodka.exe", "VODKA-BUILD-ID:952bdc558a8d-20261218183125;",
     1797618883, 0x441c000, 0xcb740f, 0xfa5180, 0x2a5630, 0x2a5890, 0x2a7090, 0x16b6,
     parseDigest("df285f127124b87caed84467d0682a210f6012bfeeff327e5afcd0a4d1771d17")},
    {"VODKA RDNA 1.4.2-pre.4 (znver5)", L"vodka-znver5.exe", "VODKA-BUILD-ID:952bdc558a8d-20261218183125;",
     1797619121, 0x444d000, 0xcf1f57, 0xfdfd10, 0x2a8720, 0x2a8980, 0x2aa180, 0x16b6,
     parseDigest("4c58977b28f96e9e156ff153ddd477547ab9f189b28d50b616e41bc5e598a044")},
    {"Bandaid 0.0.4", L"larp.exe", "",
     1797618289, 0x61e3000, 0, 0x1a9f9b0, 0x5433e0, 0x544660, 0x8ebea0, 0x14cc,
     parseDigest("d391161859881b9a34ba6159526726636bd1da83b70a0e0e3f29f205cdcbd537")},
    {"LARP More Better 0.8.1", L"larp.exe", "",
     1797837011, 0x4f7c000, 0, 0x1545c38, 0x8f3930, 0x1484a0, 0x21d2d0, 0x1b4b,
     parseDigest("0638bf6fcb771dec0bfc9d06502de09364001d5da02da3794e6772fc95fda01b")},
    {"LARP More Better 0.8.1 (znver5)", L"larp-znver5.exe", "",
     1797836525, 0x4fa0000, 0, 0x1575220, 0x8df0d0, 0x167d60, 0x22da10, 0x1b2f,
     parseDigest("6bd886db334bfb93a3d02447da27586bba02a52ac5eb5615bc7c85077befbc61")},
    {"Kestrel 3.7.2", L"kestrel.exe", "",
     1797618575, 0x3237000, 0, 0xf1e2f0, 0x3f6370, 0x3f69c0, 0x3f7530, 0xab2,
     parseDigest("bf5becbbdac94b0da3934c861336488359dcef31c11dcb341b5b14c2074bdced")},
    {"LimberDev 2026.16.10.02", L"LimberDev.exe", "VODKA-BUILD-ID:dev;",
     1797393418, 0x45fc000, 0xdbb4cf, 0x1133948, 0x37e320, 0x37e670, 0x380910, 0x2021,
     parseDigest("fe2917c41918774fe907943d7c5cd91ac3f105dcc04197581223c42a43f2133f")},
    {"LinkoArts 0.48.34", L"LinkoArts-VI.exe", "",
     1797369629, 0x3780000, 0, 0x12f64d0, 0x2c7480, 0x2c77f0, 0x2c8f80, 0x1660,
     parseDigest("67d500a9beb63866d3357694a2566e99c910b5acef7f2f2710b297b290dff104")},
    {"VIvid-8GB 1.1.1", L"VIvid.exe", "",
     1797285435, 0x2f02000, 0, 0xb30848, 0x40c490, 0x40c730, 0x35f5d0, 0xd22,
     parseDigest("b675856e5ab6f3d5170dce05dcdf85aeab6b3b04ddf1cd69d01fb18a3b1d4808")},
};

static_assert([] {
    for (const auto& r : builds) {
        if (r.exe.empty() || !r.imageSize || (r.build.empty() != (r.buildRva == 0)) ||
            r.buildRva >= r.imageSize || r.build.size() > r.imageSize - r.buildRva ||
            !r.tableRva || r.tableRva % 8 || r.tableRva >= r.imageSize || 82 * 8 > r.imageSize - r.tableRva ||
            !r.intervalRva || r.intervalRva >= r.imageSize || !r.statsRva || r.statsRva >= r.imageSize ||
            !r.waitRva || r.waitRva >= r.imageSize || !r.waitSize || r.waitSize > r.imageSize - r.waitRva)
            return false;
        for (const auto& other : builds) {
            if (&other != &r && r.stamp == other.stamp && r.imageSize == other.imageSize &&
                r.exe == other.exe) return false;
        }
    }
    return true;
}(), "Invalid or ambiguous runtime profile");
} // namespace menu

/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#include <field/media/AudioField.h>
#include <field/media/DocField.h>
#include <field/media/ImageField.h>
#include <field/media/VideoField.h>
#include <model/TModel.h>
#include "support/TestApp.h"

using namespace essais;

namespace samples {

/** Une fiche avec tous les genres de fichiers. */
class Sheet : public TModel<Sheet> {
    TM_SCHEMA(Sheet, "ai.tambo.tmodeler.samples", TF(name), TF(photo), TF(voice), TF(clip), TF(contract), TF(piece))
    TextField name;
    ImageField photo = ImageField().maxWidth(100);
    AudioField voice = AudioField().maxDuration(5);
    VideoField clip;
    DocField contract = DocField().include(DocType::PDF, DocType::DOCX);
    FileField piece = FileField().size(3, 20);
};
TM_MANAGER(Sheet)

} // namespace samples

namespace {

using Octets = std::vector<unsigned char>;

/** Le début d'une image PNG de cette taille. */
Octets png(unsigned w, unsigned h) {
    Octets b = { 0x89, 'P', 'N', 'G', 13, 10, 26, 10, 0, 0, 0, 13, 'I', 'H', 'D', 'R' };
    for (const unsigned v : { w, h }) for (int i = 3; i >= 0; i--) b.push_back(static_cast<unsigned char>(v >> 8 * i));
    b.insert(b.end(), 9, 0);
    return b;
}

/** Un son WAV de [seconds] secondes, vide de son contenu. */
Octets wav(unsigned seconds, unsigned perSecond = 16000) {
    Octets b;
    const auto text = [&](const char* s) { while (*s) b.push_back(static_cast<unsigned char>(*s++)); };
    const auto number = [&](unsigned v, int n) { for (int i = 0; i < n; i++) b.push_back(static_cast<unsigned char>(v >> 8 * i)); };
    text("RIFF"); number(36, 4); text("WAVEfmt "); number(16, 4);
    number(1, 2); number(1, 2); number(perSecond / 2, 4); number(perSecond, 4); number(2, 2); number(16, 2);
    text("LIST"); number(3, 4); text("abc"); number(0, 1);                  // un morceau de taille impaire est complété
    text("data"); number(seconds * perSecond, 4);
    return b;
}

TFile fichier(const TFile& dir, const std::string& name, const Octets& bytes = { 'a', 'b', 'c', 'd' }) {
    const TFile f(dir, name);
    f.writeBytes(bytes);
    return f;
}

template <class F>
std::string erreur(F f) {
    try { f(); } catch (const std::exception& e) { return e.what(); }
    return "";
}

} // namespace

// ---------------------------------------------------------------- TFile

class TFileTest : public ::testing::Test {
protected:
    TFile dir{ dossier("fichiers") };
    ~TFileTest() override { dir.deleteRecursively(); }
};

TEST_F(TFileTest, ecrireEtLire) {
    const TFile f(dir, "note été 日本.txt");
    EXPECT_FALSE(f.exists());
    EXPECT_EQ(f.length(), 0);
    f.writeText("un\r\ndeux\ntrois é");
    f.appendTextChunk("\nquatre");
    EXPECT_TRUE(f.exists());
    EXPECT_EQ(f.readText(), "un\r\ndeux\ntrois é\nquatre");
    EXPECT_EQ(f.readLines(2), (Textes{ "un", "deux" }));
    EXPECT_EQ(f.readLines(99).size(), 4u);
    EXPECT_EQ(TFile(dir, "x").exists(), false);
    f.writeText("été");
    EXPECT_EQ(f.readChars(2), "ét") << "un caractère, pas un octet";
    f.writeBytes({ 0, 1, 2, 255, 10, 13 });
    f.appendBytesChunk({ 7 });
    EXPECT_EQ(f.readBytes(), (Octets{ 0, 1, 2, 255, 10, 13, 7 }));
    EXPECT_EQ(f.readBytesChunk(3), (Octets{ 0, 1, 2 }));
    EXPECT_THROW((void)TFile(dir, "absent.txt").readText(), std::runtime_error);
    EXPECT_THROW(TFile(dir, "absent/x.txt").writeText("x"), std::runtime_error);
}

TEST_F(TFileTest, sonNomEtSonChemin) {
    const TFile f = fichier(dir, "Photo.De Moi.JPG");
    EXPECT_EQ(f.name(), "Photo.De Moi.JPG");
    EXPECT_EQ(f.extension(), "jpg");
    EXPECT_EQ(f.mimeType(), "image/jpeg");
    EXPECT_EQ(f.typeCategory(), FileCategory::IMAGE);
    EXPECT_EQ(f.path(), dir.path() + "/Photo.De Moi.JPG");
    EXPECT_EQ(f.parent().path(), dir.path());
    EXPECT_EQ(f.url(), "");
    EXPECT_EQ(TFile("https://tamboai.co/a.png").url(), "https://tamboai.co/a.png");
    EXPECT_EQ(TFile("https://tamboai.co/a.png").path(), "https://tamboai.co/a.png");
    EXPECT_EQ(TFile("a/b").extension(), "");
    EXPECT_FALSE(TFile().exists());
    EXPECT_EQ(TFile("x.docx").typeCategory(), FileCategory::DOCUMENT);
    EXPECT_EQ(TFile("x.webp").mimeType(), "image/webp");
    EXPECT_EQ(TFile("x.xyz").mimeType(), "application/octet-stream");
    EXPECT_GT(f.lastModified(), 1600000000000);
}

TEST_F(TFileTest, saTaille) {
    EXPECT_EQ(fichier(dir, "a").humanSize(), "4.0 B");
    EXPECT_EQ(fichier(dir, "b", Octets(1536)).humanSize(), "1.5 KB");
    EXPECT_EQ(fichier(dir, "c", Octets(3 * 1024 * 1024)).humanSize(), "3.0 MB");
}

TEST_F(TFileTest, copierDeplacerRenommer) {
    TFile f = fichier(dir, "a.txt");
    const TFile b(dir, "b.txt"), c = fichier(dir, "c.txt", { 'z' });
    EXPECT_TRUE(f.copyTo(b));
    EXPECT_FALSE(f.copyTo(c)) << "il y a déjà un fichier";
    EXPECT_EQ(c.readText(), "z");
    EXPECT_TRUE(f.copyTo(c, true));
    EXPECT_EQ(c.readText(), "abcd");
    EXPECT_FALSE(f.sameAs(b));
    EXPECT_TRUE(f.sameAs(TFile(dir, "a.txt")));
    EXPECT_FALSE(f.renameTo("b.txt")) << "il y a déjà un fichier";
    EXPECT_TRUE(f.renameTo("d.txt"));
    EXPECT_EQ(f.name(), "d.txt") << "l'objet désigne le nouveau";
    EXPECT_FALSE(TFile(dir, "a.txt").exists());
    EXPECT_TRUE(f.moveTo(b, true));
    EXPECT_FALSE(f.exists());
    EXPECT_EQ(dir.listFiles().size(), 2u);
}

TEST_F(TFileTest, lesDossiers) {
    const TFile deep(dir, "x/y/z");
    EXPECT_FALSE(deep.mkdir()) << "il manque ses parents";
    EXPECT_TRUE(deep.mkdirs());
    EXPECT_TRUE(deep.isDirectory());
    fichier(deep, "a");
    EXPECT_FALSE(TFile(dir, "x").del()) << "il n'est pas vide";
    EXPECT_TRUE(dir.clearDir());
    EXPECT_TRUE(dir.exists());
    EXPECT_TRUE(dir.listFiles().empty());
    EXPECT_FALSE(TFile(dir, "rien").deleteRecursively());
    const TFile t = TFile::tempFile("essai", ".txt"), u = TFile::tempFile("essai", ".txt");
    EXPECT_TRUE(t.exists());
    EXPECT_NE(t.path(), u.path());
    EXPECT_TRUE(t.del() && u.del());
}

TEST_F(TFileTest, laTailleDUneImageEtLaDureeDUnSon) {
    const TFile p = fichier(dir, "a.png", png(640, 480));
    EXPECT_EQ(p.getImageWidth(), 640);
    EXPECT_EQ(p.getImageHeight(), 480);
    const TFile g = fichier(dir, "a.gif", { 'G', 'I', 'F', '8', '9', 'a', 0x20, 0x03, 0x58, 0x02, 0, 0 });
    EXPECT_EQ(g.getImageWidth(), 800);
    EXPECT_EQ(g.getImageHeight(), 600);
    const TFile j = fichier(dir, "a.jpg", { 0xFF, 0xD8, 0xFF, 0xE0, 0, 4, 1, 2, 0xFF, 0xC0, 0, 17, 8, 0x01, 0x2C, 0x01, 0x90, 3 });
    EXPECT_EQ(j.getImageWidth(), 400);
    EXPECT_EQ(j.getImageHeight(), 300);
    EXPECT_EQ(fichier(dir, "faux.png").getImageWidth(), 0) << "illisible";
    const TFile w = fichier(dir, "a.wav", wav(12));
    EXPECT_EQ(w.getAudioDuration(), 12);
    EXPECT_EQ(w.getAudioBitrate(), 128);
    EXPECT_EQ(p.getAudioDuration(), 0);
}

// ---------------------------------------------------------------- les champs

class MediaFieldTest : public TModelerTest {
protected:
    TFile dir{ dossier("medias") };
    ~MediaFieldTest() override { dir.deleteRecursively(); }
    void seed() override { inData([] { Sheet::tms.clear(); }); }
};

TEST_F(MediaFieldTest, unFichierSEnregistreEtSeRelit) {
    const TFile p = fichier(dir, "moi.png", png(64, 48));
    const std::int64_t key = inData([&] {
        Sheet s;
        s.name = "Akwa";
        s.photo = p;
        s.piece = "https://tamboai.co/piece.txt";
        s.save();
        return s._id.get();
    });
    const Sheet s = inData([&] { return Sheet::tms.getByKey(key); });
    EXPECT_EQ(s.photo.get().path(), p.path());
    EXPECT_EQ(s.photo.file().getImageWidth(), 64);
    EXPECT_EQ(s.piece.get().url(), "https://tamboai.co/piece.txt");
    EXPECT_FALSE(s.voice.exists());
    EXPECT_EQ(inData([&] { return Sheet::tms.filter([&](auto& x) { return x.photo == p; }).size(); }), 1);
}

TEST_F(MediaFieldTest, unFichierRefuseDitPourquoi) {
    Sheet s;
    const TFile texte = fichier(dir, "a.txt");
    EXPECT_EQ(erreur([&] { s.photo = texte; }), "Invalid file : " + texte.path() + " (extension « txt » pas acceptée)");
    EXPECT_FALSE(s.photo.exists()) << "le champ garde ce qu'il avait";
    EXPECT_NE(erreur([&] { s.photo = TFile(dir, "absent.png"); }).find("il n'existe pas"), std::string::npos);
    EXPECT_NE(erreur([&] { s.photo = dir; }).find("c'est un dossier"), std::string::npos);
    EXPECT_NE(erreur([&] { s.photo = fichier(dir, "grande.png", png(200, 10)); }).find("image trop grande (200 x 10)"), std::string::npos);
    EXPECT_NE(erreur([&] { s.piece = fichier(dir, "b", { 'a' }); }).find("trop petit (1.0 B)"), std::string::npos);
    EXPECT_NE(erreur([&] { s.piece = fichier(dir, "c", Octets(21)); }).find("trop gros (21.0 B)"), std::string::npos);
    EXPECT_NE(erreur([&] { s.voice = fichier(dir, "long.wav", wav(6)); }).find("trop long"), std::string::npos);
    EXPECT_NE(erreur([&] { s.contract = texte; }).find("extension « txt » pas acceptée"), std::string::npos) << "seulement PDF et DOCX";
    EXPECT_EQ(erreur([&] {
        s.voice = fichier(dir, "court.wav", wav(4));
        s.contract = fichier(dir, "contrat.PDF");
        s.clip = fichier(dir, "clip.mp4");
        s.piece = texte;
        s.piece = Octets().empty() ? "adresse/libre" : "";
    }), "");
    EXPECT_EQ(cellText(s.piece.getValue()), "adresse/libre");
}

TEST_F(MediaFieldTest, chaqueGenreASesExtensions) {
    EXPECT_TRUE(DocField().isValid(fichier(dir, "a.csv")));
    EXPECT_FALSE(DocField().exclude(DocType::CSV).isValid(TFile(dir, "a.csv")));
    EXPECT_TRUE(DocField().exclude(DocType::CSV).isValid(fichier(dir, "a.rtf")));
    EXPECT_TRUE(ImageField().isValid(fichier(dir, "a.webp")));
    EXPECT_FALSE(ImageField().minWidth(10).isValid(TFile(dir, "a.webp"))) << "sa taille ne se lit pas";
    EXPECT_TRUE(VideoField().isValid(fichier(dir, "a.mkv")));
    EXPECT_FALSE(VideoField().isValid(TFile(dir, "a.csv")));
    EXPECT_TRUE(AudioField().maxBitrate(128).isValid(fichier(dir, "a.wav", wav(1))));
    EXPECT_FALSE(AudioField().maxBitrate(64).isValid(TFile(dir, "a.wav")));
    EXPECT_TRUE(FileField().extension("abc").mimeType("application/octet-stream").isValid(fichier(dir, "x.ABC")));
}

TEST_F(MediaFieldTest, lesCheminsRelatifsAuDossierDuChamp) {
    ImageField photo = ImageField().localDir(dir.path()).serverDir("photos");
    TFile(dir, "photos").mkdirs();
    const TFile p = fichier(dir, "photos/moi.png", png(10, 10));
    photo = p;
    EXPECT_EQ(cellText(photo.getValue()), "photos/moi.png");
    EXPECT_EQ(photo.get().path(), p.path());
    photo = "photos/autre.png";
    EXPECT_EQ(photo.get().url(), dir.path() + "/photos/autre.png");
    EXPECT_EQ(photo.serverMediaDir(), "photos");
}

TEST_F(MediaFieldTest, lesFichiersDUnObjet) {
    Sheet s;
    s._id = 12;
    s.photo = fichier(dir, "moi.png", png(64, 48));
    s.contract = "contrats/absent.pdf";
    s.name = "Akwa";
    const auto all = s.getMedias();
    ASSERT_EQ(all.size(), 1u) << "seulement ceux qui sont sur l'appareil";
    EXPECT_EQ(all.at("12.photo").name(), "moi.png");
    EXPECT_EQ(s.getMediaFields(), (Textes{ "photo", "voice", "clip", "contract", "piece" }));
    EXPECT_TRUE(s.getMediaFields(false).empty());
    s.photo = "/media/moi.png";
    s.notifyMedias("https://api.tamboai.co", "https://api.tamboai.co/media");
    EXPECT_EQ(cellText(s.photo.getValue()), "https://api.tamboai.co/media/moi.png");
    s.clearMedias(false);
    EXPECT_TRUE(s.photo.exists());
    s.clearMedias();
    EXPECT_FALSE(s.photo.exists());
    EXPECT_EQ(s.name.get(), "Akwa");
}

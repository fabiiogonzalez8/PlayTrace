#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <sys/stat.h>
#include "nx/Library.hpp"
#include "nx/Title.hpp"
#include "utils/LanguageCode.hpp"
#include "utils/NX.hpp"

#define CUSTOM_DIR "/switch/NX-Activity-Log/custom"

#define CONTROL_SIZE (sizeof(NacpStruct) + 0x400000)

namespace NX {
    static GameInfo findGame(TitleID titleID, const std::string & key = "", const std::string & name = "", const std::string & cover = "") {
        static Library library("", Utils::nameIndexFromCode(Utils::NX::getSystemLanguageCode()));
        return library.find(titleID, key, name, cover);
    }

    Title::Title(TitleID titleID, bool installed) {
        this->titleID_ = titleID;
        this->is_installed = installed;
        this->ptr = nullptr;
        this->size = 0;

        // Get name and icon. A Switch 2 title's are larger than NsApplicationControlData, and refused for a buffer of that size.
        // The Switch 2 Edition's come first, then the plain ones, then those of an older system.
        static NsApplicationControlData * data = static_cast<NsApplicationControlData *>(malloc(CONTROL_SIZE));
        u64 got = 0;
        u32 unknown;
        if (data != nullptr) {
            for (int i = 0; i < 3 && got <= sizeof(data->nacp); i++) {
                got = 0;
                Result rc = i < 2 ? nsGetApplicationControlData2(NsApplicationControlSource_Storage, titleID, data, CONTROL_SIZE, 0, 1 - i, &got, &unknown)
                                  : nsGetApplicationControlData(NsApplicationControlSource_Storage, titleID, data, CONTROL_SIZE, &got);
                if (R_FAILED(rc)) {
                    got = 0;
                }
            }
        }
        if (got >= sizeof(data->nacp) && got <= CONTROL_SIZE) {
            this->name_ = nameFromNacp(std::string(reinterpret_cast<const char *>(&data->nacp), sizeof(data->nacp)), Utils::nameIndexFromCode(Utils::NX::getSystemLanguageCode()));
            this->setImage(std::string(reinterpret_cast<const char *>(data->icon), got - sizeof(data->nacp)));
        }

        // The console doesn't know those that only a launcher has opened, or that were deleted
        if (this->name_.empty() || this->ptr == nullptr) {
            const GameInfo info = findGame(titleID, "", this->name_);
            if (this->name_.empty()) {
                this->name_ = info.name;
            }
            if (this->ptr == nullptr) {
                this->setImage(info.image);
            }
        }
        this->finish();
    }

    Title::Title(const TitleID titleID, const std::string & name, const std::string & cover, const std::string & key) {
        this->titleID_ = titleID;
        this->is_installed = false;
        this->ptr = nullptr;
        this->size = 0;

        const GameInfo info = findGame(titleID, key, name, cover);
        this->name_ = info.name;
        this->setImage(info.image);
        this->finish();
    }

    // Never blank: the title ID and a plain icon if nothing was found
    void Title::finish() {
        this->is_known = !this->name_.empty();
        this->has_image = (this->ptr != nullptr);
        if (!this->is_known) {
            char id[17];
            std::snprintf(id, sizeof(id), "%016lx", static_cast<unsigned long>(this->titleID_));
            this->name_ = id;
        }
        if (!this->has_image) {
            std::ifstream file("romfs:/icon/no_icon.jpg", std::ios::binary);
            this->setImage(std::string(std::istreambuf_iterator<char>(file), {}));
        }
        this->readCustom();
    }

    std::string Title::customPath() {
        char id[17];
        std::snprintf(id, sizeof(id), "%016lx", static_cast<unsigned long>(this->titleID_));
        return std::string(CUSTOM_DIR "/") + id;
    }

    void Title::readCustom() {
        std::ifstream name(this->customPath() + ".txt", std::ios::binary), image(this->customPath() + ".img", std::ios::binary);
        this->own_name = std::string(std::istreambuf_iterator<char>(name), {});
        std::string data(std::istreambuf_iterator<char>(image), {});
        this->own_images.push_back(isImage(data) ? data : "");
    }

    static bool save(const std::string & path, const std::string & data) {
        mkdir(CUSTOM_DIR, 0777);
        std::ofstream file(path, std::ios::binary | std::ios::trunc);
        file << data;
        file.close();
        if (!file.good()) {
            std::remove(path.c_str());
        }
        return file.good();
    }

    bool Title::setCustomName(const std::string & name) {
        const bool saved = save(this->customPath() + ".txt", name);
        this->readCustom();
        return saved;
    }

    bool Title::setCustomImage(const std::string & path) {
        std::ifstream file(path, std::ios::binary);
        const std::string data(std::istreambuf_iterator<char>(file), {});
        const bool saved = isImage(data) && save(this->customPath() + ".img", data);
        this->readCustom();
        return saved;
    }

    void Title::removeCustom() {
        std::remove((this->customPath() + ".txt").c_str());
        std::remove((this->customPath() + ".img").c_str());
        this->readCustom();
    }

    bool Title::isCustom() {
        return !this->own_name.empty() || !this->own_images.back().empty();
    }

    // Takes a copy, if it's a JPEG or PNG
    void Title::setImage(const std::string & data) {
        if (!isImage(data)) {
            return;
        }
        this->ptr = static_cast<u8 *>(malloc(data.size()));
        if (this->ptr != nullptr) {
            std::memcpy(this->ptr, data.data(), data.size());
            this->size = data.size();
        }
    }

    bool Title::isKnown() {
        return this->is_known;
    }

    bool Title::hasImage() {
        return this->has_image;
    }

    TitleID Title::titleID() {
        return this->titleID_;
    }

    bool Title::isInstalled() {
        return this->is_installed;
    }

    std::string Title::name() {
        return this->own_name.empty() ? this->name_ : this->own_name;
    }

    u8 * Title::imgPtr() {
        return this->own_images.back().empty() ? this->ptr : reinterpret_cast<u8 *>(this->own_images.back().data());
    }

    u32 Title::imgSize() {
        return this->own_images.back().empty() ? this->size : this->own_images.back().size();
    }

    Title::~Title() {
        if (this->ptr != nullptr) {
            free(this->ptr);
        }
    }
};

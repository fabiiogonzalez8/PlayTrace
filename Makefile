# Builds the app and the plugin with ounce-devkit (https://github.com/ouncebrew/ounce-devkit), which goes inside the app: Application/PlayTrace.nro is all there is to install
.PHONY: all clean test

all:
	@$(MAKE) -C Plugin
	@cp Plugin/nx-activity-tracker.nso Application/romfs/
	@$(MAKE) -C Application

# On the computer, with its own compiler (not as root)
test:
	gcc -Wall -Wextra -Wno-format-truncation -o /tmp/tracker_test Plugin/test/tracker_test.c && /tmp/tracker_test
	cd Application && g++ -std=gnu++20 -Itest/stub -Iinclude -Ilibs/json/include -o /tmp/playdata_test test/playdata_test.cpp source/nx/PlayData.cpp source/nx/History.cpp source/nx/Backup.cpp && /tmp/playdata_test
	cd Application && g++ -std=gnu++20 -Wall -Itest/stub -Iinclude -o /tmp/start_test test/tracker_start_test.cpp && cd /tmp && ./start_test
	cd Application && g++ -std=gnu++20 -Wall -Wno-format-truncation -Wno-unused-function -Iinclude -o /tmp/history_test test/history_test.cpp source/nx/History.cpp source/nx/Backup.cpp && /tmp/history_test
	cd Application && g++ -std=gnu++20 -Wall -Itest/stub -Iinclude -o /tmp/language_test test/language_test.cpp && /tmp/language_test
	cd Application && g++ -std=gnu++20 -Wall -Wno-format-truncation -Wno-unused-function -Iinclude -o /tmp/library_test test/library_test.cpp source/nx/Library.cpp -lz && /tmp/library_test

clean:
	@$(MAKE) -C Application clean
	@$(MAKE) -C Plugin clean
	@rm -f Application/romfs/nx-activity-tracker.nso

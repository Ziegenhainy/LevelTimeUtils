#include "Geode/ui/Popup.hpp"
#include <Geode/Enums.hpp>
#include <Geode/Geode.hpp>
#include <Geode/binding/GJBaseGameLayer.hpp>
#include <Geode/binding/GJGameLevel.hpp>
#include <Geode/binding/GameLevelManager.hpp>
#include <Geode/binding/GameManager.hpp>
#include <Geode/binding/LevelEditorLayer.hpp>
#include <Geode/binding/PlayLayer.hpp>
#include <fmt/format.h>
#include <limits>
#include <map>

using namespace geode::prelude;

#include <Geode/modify/EndLevelLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/GJGameLevel.hpp>
#include <Geode/modify/EditLevelLayer.hpp>

#include <ninxout.options_api/API.hpp>

auto overrideLeveltimeIds = Mod::get()->getSavedValue<std::map<std::string, bool>>("override-leveltime_ids");

$on_mod(Loaded) {
	OptionsAPI::addPreLevelSettingReactiveNumeric<long>(
		"Level Timestamp",
		"level_time"_spr,
		[](GJGameLevel* lvl, long new_level_time) {
			if (lvl->m_levelType == GJLevelType::Editor) lvl->m_timestamp = new_level_time;
		},
		[](GJGameLevel* lvl){
			return lvl->m_levelType == GJLevelType::Editor ? lvl->m_timestamp : 0;
		},
		std::numeric_limits<long>::min(),
		std::numeric_limits<long>::max(),
		"Set the level time, in frames at 240fps. Set to 0 for 2.1 (position based) percent calculation. Doesn't do anything on online levels"
	);

	OptionsAPI::addPreLevelSetting<bool>(
		"Don't override level time",
		"no_override_time"_spr,
		[](GJGameLevel* lvl) { 
			if (lvl->m_levelType != GJLevelType::Editor) return;
			overrideLeveltimeIds[lvl->m_autoBackupID] = !overrideLeveltimeIds[lvl->m_autoBackupID];
			Mod::get()->setSavedValue<std::map<std::string, bool>>("override-leveltime_ids", overrideLeveltimeIds);
		},
		[](GJGameLevel* lvl) { 
			if (lvl->m_levelType != GJLevelType::Editor) return false;
			return overrideLeveltimeIds[lvl->m_autoBackupID];
		},
		"Prevents level time from being overridden when beating the level. Doesn't do anything on online levels."
	);
}

class $modify(HookedPlayLayer, PlayLayer) {
	struct Fields {
		int m_completionTimestamp = 0;
		bool m_override_timestamp = false;
		int m_old_timestamp = -1;
	};

	void onQuit() {
		log::debug("{}", m_level->m_timestamp);
		int safe_timestamp = m_level->m_timestamp;
		PlayLayer::onQuit();
		if (m_level->m_levelType == GJLevelType::Editor &&
			overrideLeveltimeIds[m_level->m_autoBackupID] && 
			m_fields->m_old_timestamp != -1)
			m_level->m_timestamp = m_fields->m_old_timestamp;
		
		else m_level->m_timestamp = safe_timestamp;
		log::debug("{}", m_level->m_timestamp);

	}

	void levelComplete() {
		m_fields->m_old_timestamp = m_level->m_timestamp;
		PlayLayer::levelComplete();
		m_fields->m_override_timestamp = false;
		m_fields->m_completionTimestamp = m_gameState.m_currentProgress >> 1;
		if (m_level->m_levelType == GJLevelType::Editor && overrideLeveltimeIds[m_level->m_autoBackupID]) m_level->m_timestamp = m_fields->m_old_timestamp;
	}

	void onMyButton(CCObject*) {
		// FLAlertLayer::create("Geode", fmt::format("Nya is {}, boobie is {}", this->m_playLayer->m_level->m_timestamp, static_cast<HookedPlayLayer*>(this->m_playLayer)->m_fields->m_tempTimestamp), "OK")->show();
		geode::createQuickPopup(
			"Override Level Length",
			"Are you sure you wanna override the level time?", 
			"Cancel", 
			"Yes",
			[this](auto, bool btn2) {
				if (btn2) {
					log::info("{} {}", m_level->m_dontSave,m_level->m_savedTime);
					m_level->m_timestamp = m_fields->m_completionTimestamp != 0 ? m_fields->m_completionTimestamp : m_gameState.m_currentProgress >> 1;
					m_fields->m_override_timestamp = true;
				}
		});
	}
};


class $modify(HookedPauseLayer, PauseLayer) {
	void customSetup() {
		PauseLayer::customSetup();
		if (PlayLayer::get() == nullptr || PlayLayer::get()->m_level->m_levelType != GJLevelType::Editor) return;

		auto myButton = CCMenuItemSpriteExtra::create(
			CCSprite::createWithSpriteFrameName("threadBtn_timeOn_001.png"),
			this,
			menu_selector(HookedPauseLayer::onMyButton)
		);
		auto menu = m_mainLayer->getChildByID("left-button-menu");
		menu->addChild(myButton);
		myButton->setID("level-time-override"_spr);
		menu->updateLayout();
	}

	void onMyButton(CCObject* a) {
		auto playLayer = static_cast<HookedPlayLayer*>(PlayLayer::get());
		playLayer->onMyButton(a);
	}
};

class $modify(HookedEndLevelLayer, EndLevelLayer) {
	// struct Fields {
	// 	int m_finalTime = 
	// }
	void showLayer(bool instant) {
		EndLevelLayer::showLayer(instant);
		if (m_playLayer->m_level->m_levelType != GJLevelType::Editor) return;
		log::debug("Hello from my playLayer::init hook! This layer has {} children.", this->getChildrenCount());

		auto myButton = CCMenuItemSpriteExtra::create(
			CCSprite::createWithSpriteFrameName("threadBtn_timeOn_001.png"),
			this,
			menu_selector(HookedEndLevelLayer::onMyButton)
		);
		auto menu = this->getChildByID("hide-layer-menu");
		menu->addChild(myButton);

		myButton->setID("level-time-override"_spr);
		
		menu->updateLayout();
	}	

	void onMyButton(CCObject* a) {
		static_cast<HookedPlayLayer*>(m_playLayer)->onMyButton(a);
	}
	
};

#include <Geode/Geode.hpp>
#include <Geode/modify/ProfilePage.hpp>
#include <Geode/modify/CommentCell.hpp>
#include <Geode/modify/CCMenu.hpp>
#include <Geode/loader/Log.hpp>

// Badges API
// Mod API made by Jouca

#include <string>
#include "badges/BadgeMenu.h"
#include "RescalingNode.hpp"

// Helper: Extracts priority from badge ID (format: ...-badge:{number}), returns 9999 if not found
static int getBadgePriority(CCNode* badge) {
	std::string id = geode::utils::string::toLower(badge->getID());
	if (!geode::utils::string::contains(id, "-badge:")) return 9999;

	size_t pos = id.find("-badge:");
	if (pos != std::string::npos) {
		size_t start = pos + 7;
		size_t end = id.find_first_not_of("0123456789", start);
		std::string num = id.substr(start, end == std::string::npos ? end : end - start);

		return geode::utils::numFromString<int>(num).unwrapOr(9999);
	}
	return 9999;
}

// Helper: returns a CCSprite preview for any badge node type (CCMenuItemSpriteExtra, CCSprite, or generic CCNode)
// scale multiplies the resulting sprite's scale relative to the original visual size
static CCSprite* getBadgeScaledSprite(CCNode* node, float scale = 1.0f) {
	if (!node) return nullptr;

	// CCMenuItemSpriteExtra (and subclasses like geode::Button if it derives from it)
	if (auto item = typeinfo_cast<CCMenuItemSpriteExtra*>(node)) {
		auto img = item->getNormalImage();
		if (img) {
			if (auto spr = typeinfo_cast<CCSprite*>(img)) {
				auto copy = CCSprite::createWithSpriteFrame(spr->displayFrame());
				copy->setScale(img->getScale() * scale);
				return copy;
			}
			// image is a generic CCNode — fall through and render it
			node = img;
		}
	} else if (auto spr = typeinfo_cast<CCSprite*>(node)) {
		auto copy = CCSprite::createWithSpriteFrame(spr->displayFrame());
		copy->setScale(spr->getScale() * scale);
		return copy;
	}

	// Generic CCNode fallback: render to texture
	auto sz = node->getContentSize();
	float nodeScale = node->getScale();
	float rtW = std::max(sz.width * nodeScale, 1.0f);
	float rtH = std::max(sz.height * nodeScale, 1.0f);

	auto rt = CCRenderTexture::create((int)rtW, (int)rtH);
	if (!rt) return CCSprite::createWithSpriteFrameName("GJ_profileButton_001.png");

	auto prevPos = node->getPosition();
	auto prevAP = node->getAnchorPoint();
	node->setAnchorPoint({0.5f, 0.5f});
	node->setPosition({rtW / 2, rtH / 2});

	rt->beginWithClear(0, 0, 0, 0);
	node->visit();
	rt->end();

	node->setPosition(prevPos);
	node->setAnchorPoint(prevAP);

	auto result = CCSprite::createWithTexture(rt->getSprite()->getTexture());
	result->setScale(scale);
	return result;
}

// Helper: Sorts a CCArray* of badges by priority (lowest first)
static CCArray* sortBadgesByPriority(CCArray* badges) {
	std::vector<CCNode*> badgeVec;

	for (CCNode* badge : CCArrayExt<CCNode*>(badges)) {
		if (!badge) continue;
		badgeVec.push_back(badge);
	}
	std::sort(badgeVec.begin(), badgeVec.end(), [](CCNode* a, CCNode* b) {
		return getBadgePriority(a) < getBadgePriority(b);
	});
	CCArray* sorted = CCArray::create();
	for (auto* b : badgeVec) sorted->addObject(b);
	return sorted;
}

class $modify(CustomCommentCell, CommentCell) {
	struct Fields {
		bool loaded = false;
		bool plus_badge = false;
		bool pressed = false;
		int badgeCount = 0;
		BadgeMenu* badgeMenu = nullptr;
	};

	static void onModify(auto& self) {
		(void)self.setHookPriority("CommentCell::loadFromComment", INT_MIN);
	}

	void updateBadges(CCArray* childsToRemove, CCMenu* username_menu, CCArray* badges) {
		// Remove all badges from the layer
		CommentCell* cell = this;
		for (CCNode* childObj : CCArrayExt<CCNode*>(childsToRemove)) {
			if (!childObj) continue;
			childObj->removeFromParent();
		}

		// Sort badges by priority before displaying
		CCArray* sortedBadges = sortBadgesByPriority(badges);
		m_fields->badgeCount = sortedBadges->count();

		// determine which badge to select as the first and foremost badge
		CCNode* posterBoyBadge = nullptr;
		for (CCNode* badge : CCArrayExt<CCNode*>(sortedBadges)) {
			if (!badge) continue;
			posterBoyBadge = badge;
			break;
		}

		// If there is only one badge, let it on the layer
		if (sortedBadges->count() == 1 && posterBoyBadge) {
			m_fields->plus_badge = false;
			if (this->getChildByIDRecursive("percentage-label")) {
				username_menu->insertBefore(posterBoyBadge, cell->getChildByIDRecursive("percentage-label"));
			} else {
				username_menu->addChild(posterBoyBadge);
			}
		}

		// If there are more than one badge, create the badge menu
		if (sortedBadges->count() > 1) {
			CCSprite* child_spr = posterBoyBadge
				? getBadgeScaledSprite(posterBoyBadge)
				: CCSprite::createWithSpriteFrameName("GJ_profileButton_001.png");
			if (!child_spr) child_spr = CCSprite::createWithSpriteFrameName("GJ_profileButton_001.png");

			CCSprite* badge_plus = CCSprite::create("plusLittleBtn.png"_spr);
			badge_plus->setID("badgeAPI-plus-btn-spr");
			CCNode* badge_plus_node = RescalingNode::create(badge_plus, { child_spr->getContentSize().width * 0.4f, child_spr->getContentSize().height * 0.4f });
			badge_plus_node->setPosition({child_spr->getContentSize().width * 0.7f, 0.f});
			if (child_spr) child_spr->addChild(badge_plus_node);

			auto badge_plus_item = CCMenuItemSpriteExtra::create(child_spr, this, menu_selector(CustomCommentCell::onBadgePlus));
			badge_plus_item->setUserObject(sortedBadges);
			badge_plus_item->setID("badgeAPI-plus-badge");
			badge_plus_item->setPosition(CCPoint { -5.f, -1.f });

			CCMenuItemSpriteExtra* badge_api_plus = typeinfo_cast<CCMenuItemSpriteExtra*>(this->getChildByIDRecursive("badgeAPI-plus-badge"));
			if (badge_api_plus) {
				badge_api_plus->removeFromParent();
			}

			if (cell->getChildByIDRecursive("percentage-label") != nullptr) {
				username_menu->insertBefore(badge_plus_item, cell->getChildByIDRecursive("percentage-label"));
			} else {
				username_menu->addChild(badge_plus_item);
			}

			username_menu->updateLayout();

			m_fields->plus_badge = true;
		}
	}

	void updateBadgesSchedule(float dt) {
		auto layer = m_mainLayer;
		int badge_count = m_fields->badgeCount;

		CCMenu* username_menu = typeinfo_cast<CCMenu*>(layer->getChildByIDRecursive("username-menu"));
		if (!username_menu) return;

		if (!m_fields->loaded) return;

		CCArray* childsToRemoveTemp = CCArray::create();
		CCArray* temp = CCArray::create();
		for (CCNode* child : username_menu->getChildrenExt()) {
			if (!child) continue;
			std::string child_id = geode::utils::string::toLower(child->getID());
            if (child_id == "badgeapi-plus-badge") continue;
            if (!geode::utils::string::contains(child_id, "-badge")) continue;
			childsToRemoveTemp->addObject(child);
			temp->addObject(child);
		}

		CCMenuItemSpriteExtra* badge_api_plus = typeinfo_cast<CCMenuItemSpriteExtra*>(this->getChildByIDRecursive("badgeAPI-plus-badge"));
		if (badge_api_plus) {
			auto badge_api_plus_item = static_cast<CCArray*>(static_cast<CCNode*>(badge_api_plus)->getUserObject());

			for (CCNode* child : CCArrayExt<CCNode*>(badge_api_plus_item)) {
				if (!child) continue;
				auto user_child = username_menu->getChildByIDRecursive(child->getID());
				if (!user_child) continue;
				user_child->removeFromParent();
			}
			username_menu->updateLayout(); // update layout once outside of the loop
			
			CCArray* temp2 = CCArray::create();
			for (CCNode* child : CCArrayExt<CCNode*>(badge_api_plus_item)) {
				if (!child) continue;
				temp2->addObject(child);
			}

			for (CCNode* child : CCArrayExt<CCNode*>(temp)) {
				if (!child) continue;
				bool found = false;
				for (CCNode* child2 : CCArrayExt<CCNode*>(badge_api_plus_item)) {
					if (!child2) continue;
					if (child->getID() != child2->getID()) continue;
					found = true;
					break;
				}
				if (!found) temp2->addObject(child);
			}

			temp = temp2;
		}

		if (m_fields->badgeCount < temp->count()) {
			updateBadges(childsToRemoveTemp, username_menu, temp);
		}
	}

	void onBadgePlus(CCObject* pSender) {
		auto childs = static_cast<CCArray*>(static_cast<CCNode*>(pSender)->getUserObject());
		// Sort by priority before showing in menu
		CCArray* sortedBadges = sortBadgesByPriority(childs);
		// rescale the badges — handle CCMenuItemSpriteExtra, CCSprite, and generic CCNode
		CCArray* childsRescaled = CCArray::create();
		for (int i = 0; i < sortedBadges->count(); i++) {
			CCNode* badge = static_cast<CCNode*>(sortedBadges->objectAtIndex(i));
			if (!badge) continue;

			if (auto child = typeinfo_cast<CCMenuItemSpriteExtra*>(badge)) {
				auto img = child->getNormalImage();
				CCSprite* spr = img ? typeinfo_cast<CCSprite*>(img) : nullptr;
				if (spr) {
					CCSprite* newSpr = CCSprite::createWithSpriteFrame(spr->displayFrame());
					newSpr->setScale(img->getScale() * 1.5f);
					auto newBtn = CCMenuItemSpriteExtra::create(newSpr, child->m_pListener, child->m_pfnSelector);
					newBtn->setID(child->getID());
					newBtn->setTag(child->getTag());
					newBtn->setUserObject(child->getUserObject());
					newBtn->updateSprite();
					childsRescaled->addObject(newBtn);
				} else {
					// non-CCSprite image: render to sprite at 1.5x
					CCSprite* preview = getBadgeScaledSprite(badge, 1.5f);
					childsRescaled->addObject(preview ? static_cast<CCNode*>(preview) : badge);
				}
			} else if (auto spr = typeinfo_cast<CCSprite*>(badge)) {
				CCSprite* copy = CCSprite::createWithSpriteFrame(spr->displayFrame());
				copy->setScale(spr->getScale() * 1.5f);
				childsRescaled->addObject(copy);
			} else {
				// Generic CCNode (e.g. geode::Button as CCMenu, custom nodes)
				CCSprite* preview = getBadgeScaledSprite(badge, 1.5f);
				childsRescaled->addObject(preview ? static_cast<CCNode*>(preview) : badge);
			}
		}
		m_fields->badgeMenu = BadgeMenu::scene(childsRescaled);
	}
	
	void loadFromComment(GJComment* p0) {
		if (this->getChildByIDRecursive("mod-badge")) this->getChildByIDRecursive("mod-badge")->removeFromParent();

		CommentCell::loadFromComment(p0);

		if (m_fields->loaded) return;

		m_fields->loaded = true;

		auto layer = m_mainLayer;

		CCMenu* username_menu = typeinfo_cast<CCMenu*>(layer->getChildByIDRecursive("username-menu"));
		if (!username_menu) return;

		this->schedule(schedule_selector(CustomCommentCell::updateBadgesSchedule), 0.0f);
	}
};

class $modify(CustomProfilePage, ProfilePage) {
	struct Fields {
		bool loaded = false;
		bool plus_badge = false;
		int badgeCount = 0;
		BadgeMenu* badgeMenu = nullptr;
	};

	static void onModify(auto& self) {
		(void)self.setHookPriority("ProfilePage::loadPageFromUserInfo", INT_MIN);
	}

	void updateBadges(CCArray* childsToRemove, CCMenu* username_menu, CCLabelBMFont* label, CCArray* badges) {
		// Remove all badges from the layer
		CCObject* childObj;
		for (CCNode* child : CCArrayExt<CCNode*>(childsToRemove)) {
			if (!child) continue;
			child->removeFromParent();
		}

		// Sort badges by priority before displaying
		CCArray* sortedBadges = sortBadgesByPriority(badges);
		m_fields->badgeCount = sortedBadges->count();

		// determine which badge to select as the first and foremost badge
		CCNode* posterBoyBadge = nullptr;
		for (CCNode* badge : CCArrayExt<CCNode*>(sortedBadges)) {
			if (!badge) continue;
			posterBoyBadge = badge;
			break;
		}

		// If there is only one badge, let it on the layer
		if (sortedBadges->count() == 1 && posterBoyBadge) {
			m_fields->plus_badge = false;
			username_menu->addChild(posterBoyBadge);
		}

		// If there are more than one badge, create the badge menu
		if (sortedBadges->count() > 1) {
			CCSprite* child_spr = posterBoyBadge
				? getBadgeScaledSprite(posterBoyBadge)
				: CCSprite::createWithSpriteFrameName("GJ_profileButton_001.png");
			if (!child_spr) child_spr = CCSprite::createWithSpriteFrameName("GJ_profileButton_001.png");

			CCSprite* badge_plus = CCSprite::create("plusLittleBtn.png"_spr);
			badge_plus->setID("badgeAPI-plus-btn-spr");
			CCNode* badge_plus_node = RescalingNode::create(badge_plus, { child_spr->getContentSize().width * 0.4f, child_spr->getContentSize().height * 0.4f });
			badge_plus_node->setPosition({child_spr->getContentSize().width * 0.7f, 0.f});
			if (child_spr) child_spr->addChild(badge_plus_node);

			auto badge_plus_item = CCMenuItemSpriteExtra::create(child_spr, this, menu_selector(CustomProfilePage::onBadgePlus));
			badge_plus_item->setUserObject(sortedBadges);
			badge_plus_item->setID("badgeAPI-plus-badge");
			badge_plus_item->setPosition(label->getPosition() + CCPoint { -5.f, -1.f });

			CCMenuItemSpriteExtra* badge_api_plus = typeinfo_cast<CCMenuItemSpriteExtra*>(this->getChildByIDRecursive("badgeAPI-plus-badge"));
			if (badge_api_plus) {
				badge_api_plus->removeFromParent();
			}    
			username_menu->addChild(badge_plus_item);

			username_menu->updateLayout();

			m_fields->plus_badge = true;
		}
	}

	void updateBadgesSchedule(float dt) {
		auto layer = m_mainLayer;
		int badge_count = m_fields->badgeCount;

		CCMenu* username_menu = typeinfo_cast<CCMenu*>(layer->getChildByIDRecursive("username-menu"));
		if (!username_menu) return;

		CCLabelBMFont* label = typeinfo_cast<CCLabelBMFont*>(layer->getChildByIDRecursive("username-label"));
		if (!label) return;

		if (!m_fields->loaded) {
			return;
		}

		CCArray* childsToRemoveTemp = CCArray::create();
		CCArray* temp = CCArray::create();
		CCObject* childObj;
		for (CCNode* child : username_menu->getChildrenExt()) {
			if (!child) continue;
			std::string child_id = geode::utils::string::toLower(child->getID());
        	if (child_id == "badgeapi-plus-badge") continue;
            if (!geode::utils::string::contains(child_id, "-badge")) continue;
			childsToRemoveTemp->addObject(child);
			temp->addObject(child);
		}

		CCMenuItemSpriteExtra* badge_api_plus = typeinfo_cast<CCMenuItemSpriteExtra*>(this->getChildByIDRecursive("badgeAPI-plus-badge"));
		if (badge_api_plus) {
			auto badge_api_plus_item = static_cast<CCArray*>(static_cast<CCNode*>(badge_api_plus)->getUserObject());

			for (CCNode* child : CCArrayExt<CCNode*>(badge_api_plus_item)) {
				if (!child) continue;
				auto user_child = username_menu->getChildByIDRecursive(child->getID());
				if (!user_child) continue;
				user_child->removeFromParent();
			}
			username_menu->updateLayout(); // update layout once after loop finishes
			
			CCArray* temp2 = CCArray::create();
			for (CCNode* node : CCArrayExt<CCNode*>(badge_api_plus_item)) {
				if (!node) continue;
				temp2->addObject(node);
			}

			for (CCNode* child : CCArrayExt<CCNode*>(temp)) {
				if (!child) continue;
				bool found = false;
				for (CCNode* child2 : CCArrayExt<CCNode*>(badge_api_plus_item)) {
					if (!child2) continue;
					if (child->getID() != child2->getID()) continue;
					found = true;
					break;
				}
				if (!found) temp2->addObject(child);
			}

			temp = temp2;
		}

		if (m_fields->badgeCount < temp->count()) {
			updateBadges(childsToRemoveTemp, username_menu, label, temp);
		}
	}

	void onBadgePlus(CCObject* pSender) {
		auto childs = static_cast<CCArray*>(static_cast<CCNode*>(pSender)->getUserObject());
		// Sort by priority before showing in menu
		CCArray* sortedBadges = sortBadgesByPriority(childs);
		m_fields->badgeMenu = BadgeMenu::scene(sortedBadges);
	}

	void usernameMenuFixer(float dt) {
        auto winSize = CCDirector::sharedDirector()->getWinSize();
        auto usernameMenu = m_mainLayer->getChildByID("username-menu");
        if (usernameMenu->getChildrenCount() > 1) {
            usernameMenu->setPositionX(winSize.width / 2.1);
        }
    }

	void loadPageFromUserInfo(GJUserScore* a2) {
		if (this->getChildByIDRecursive("mod-badge")) this->getChildByIDRecursive("mod-badge")->removeFromParent();

		ProfilePage::loadPageFromUserInfo(a2);

		if (m_fields->loaded) {
			return;
		}

		m_fields->loaded = true;

		auto layer = m_mainLayer;

		CCMenu* username_menu = typeinfo_cast<CCMenu*>(layer->getChildByIDRecursive("username-menu"));
		if (!username_menu) return;

		CCLabelBMFont* label = typeinfo_cast<CCLabelBMFont*>(layer->getChildByIDRecursive("username-label"));
		if (!label) return;

		this->schedule(schedule_selector(CustomProfilePage::updateBadgesSchedule), 0.0f);
		this->schedule(schedule_selector(CustomProfilePage::usernameMenuFixer), 0.0f);
	}
};

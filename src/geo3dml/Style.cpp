#include <geo3dml/Style.h>

using namespace geo3dml;

Style::Style() {

}

Style::~Style() {
}

void Style::SetID(const std::string& id) {
	id_ = id;
}

std::string Style::GetID() const {
	return id_;
}

void Style::SetName(const std::string& name) {
	name_ = name;
}

std::string Style::GetName() const {
	return name_;
}

void Style::AddRule(StyleRule* rule) {
	if (rule == NULL) {
		return;
	}
	std::unique_ptr<StyleRule> owned(rule);
	for (const auto& existing : rules_) {
		if (existing.get() == rule) {
			return;
		}
	}
	rules_.push_back(std::move(owned));
}

int Style::GetRuleCount() const {
	return (int)rules_.size();
}

StyleRule* Style::GetRuleAt(int i) const {
	if (i < 0 || i >= static_cast<int>(rules_.size())) {
		return nullptr;
	}
	return rules_[i].get();
}

StyleRule* Style::MatchWithFeature(Feature* f) const {
	for (const auto& rule : rules_) {
		if (rule->DoesFeatureMatch(f)) {
			return rule.get();
		}
	}
	return NULL;
}

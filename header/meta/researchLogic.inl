// Included by campaignProfile.cpp inside namespace campaign.
// Knowledge follows completed research across saves and ship losses. It
// never changes the equipment inventory or a ship's loadout.
bool Profile::knowsBlueprint(std::string_view id) const {
    for (const auto& def : technologyDefs)
        if (def.reward.blueprintId && id==def.reward.blueprintId && researched(def.id)) return true;
    return false;
}

int Profile::bonus(ResearchBonus stat) const {
    int value=0;
    for (const auto& def : technologyDefs) {
        if (def.reward.bonus!=stat || !researched(def.id)) continue;
        // Academy and Lifeline each halve the remaining recruitment fee.
        if (stat==ResearchBonus::RecruitmentDiscount) value+=(100-value)*def.reward.amount/100;
        else value+=def.reward.amount;
    }
    return value;
}

bool Profile::hasAbility(ResearchAbility ability) const {
    if (ability==ResearchAbility::None) return false;
    for (const auto& def : technologyDefs)
        if (def.reward.ability==ability && researched(def.id)) return true;
    return false;
}

bool Profile::researchPromptPending() const {
    if (project != Tech::Count) return false;
    if (validTech(completedProject)) return true;
    // Round one is stored as zero. A new pilot can earn progress on the
    // first sortie. Keep an unanswered introduction in older round-two saves.
    const bool opening=(!sorties && !map.rounds) || map.rounds==1;
    return opening && !firstResearchDismissed &&
           std::all_of(researchTiers.begin(),researchTiers.end(),[](int tier){ return tier==0; });
}

bool Profile::allResearched() const {
    return std::all_of(researchTiers.begin(),researchTiers.end(),[](int tier){ return tier==tiersPerBranch; });
}

int Profile::researchRounds(Tech tech) const {
    if (!availableTo(tech,faction) || researched(tech)) return 0;
    const int work=project==tech ? researchRemaining : researchDuration(tech);
    const int rate=1+researchBonus();
    return (work+rate-1)/rate;
}

bool Profile::startResearch(Tech tech) {
    if (project != Tech::Count || !canResearch(tech)) return false;
    dismissResearchPrompt();
    project = tech;
    researchRemaining = researchDuration(tech);
    return true;
}

namespace {
void finishResearch(Profile& p, Tech tech) {
    ++p.researchTiers[branchOf(tech)];
    if (tech == p.project) {
        p.project = Tech::Count;
        p.researchRemaining = 0;
    }
    // A relic can finish work before either rival moves. Keep the result until
    // the next player turn, including across a save during a raid.
    if (p.project == Tech::Count) p.completedProject = tech;
}
}

void Profile::advanceResearch() {
    if (!canResearch(project)) return;
    researchRemaining -= 1 + researchBonus();
    if (researchRemaining <= 0) finishResearch(*this, project);
}

bool Profile::research(Tech tech, bool useStone) {
    if (!canResearch(tech)) return false;
    int& stock = useStone ? stone : aether;
    const int price = rushCost(tech, useStone, project, researchRemaining);
    if (stock < price) return false;
    stock -= price;
    finishResearch(*this, tech);
    return true;
}

void Profile::awardRelic(const Operation& op) {
    if (canResearch(project)) {
        finishResearch(*this, project);
        return;
    }
    // One eligible discovery per unfinished branch. The same operation
    // resolves the same way after a reload, without affecting flight RNG.
    Tech candidates[researchBranches];
    int count = 0;
    for (int row=0; row<researchBranches; ++row) {
        const auto next=techAt(faction,row,researchTiers[row]);
        if (canResearch(next)) candidates[count++]=next;
    }
    if (!count) {
        aether = cappedStock(static_cast<long long>(aether) + 500);
        return;
    }
    std::mt19937 rng((unsigned(op.round)*regionCount + op.region)*areasPerRegion + op.area);
    const int roll = std::uniform_int_distribution<int>(0,count-1)(rng);
    finishResearch(*this, candidates[roll]);
}

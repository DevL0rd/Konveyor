.pragma library
.import "index/LayoutIndex.js" as LayoutIndex
.import "index/AppearanceIndex.js" as AppearanceIndex
.import "index/MotionIndex.js" as MotionIndex
.import "index/OverviewIndex.js" as OverviewIndex
.import "index/MouseIndex.js" as MouseIndex
.import "index/TouchIndex.js" as TouchIndex
.import "index/ShortcutsIndex.js" as ShortcutsIndex
.import "index/RulesIndex.js" as RulesIndex
.import "index/MonitorsIndex.js" as MonitorsIndex
.import "index/WorkspacesIndex.js" as WorkspacesIndex
.import "index/PlasmaIndex.js" as PlasmaIndex
.import "index/TaskbarIndex.js" as TaskbarIndex
.import "index/ExperimentsIndex.js" as ExperimentsIndex

const entries = [].concat(
    LayoutIndex.entries, AppearanceIndex.entries, MotionIndex.entries, OverviewIndex.entries, MouseIndex.entries, TouchIndex.entries, ShortcutsIndex.entries,
    RulesIndex.entries, MonitorsIndex.entries, WorkspacesIndex.entries, TaskbarIndex.entries, PlasmaIndex.entries, ExperimentsIndex.entries);

function search(query) {
    const words = query.toLowerCase().split(/\s+/).filter(Boolean);
    return entries.filter(entry => {
        const haystack = (entry.label + " " + (entry.section || "") + " " + (entry.keywords || "")).toLowerCase();
        return words.every(word => haystack.includes(word));
    }).slice(0, 30);
}

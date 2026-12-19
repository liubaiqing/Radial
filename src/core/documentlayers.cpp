#include "core/document.h"

#include <algorithm>
#include <functional>
#include <utility>
#include <QUuid>

namespace trace {

QString Document::layerParent(const QString &id) const
{
    if (const auto group=m_groups.constFind(id); group!=m_groups.cend()) return group->parent;
    if (const auto *item=find(id)) return item->group;
    return {};
}

bool Document::isVisible(const Item &item) const
{
    if (item.hidden) return false;
    for (auto group=m_groups.constFind(item.group); group!=m_groups.cend(); group=m_groups.constFind(group->parent))
        if (group->hidden) return false;
    return true;
}

bool Document::isEditable(const Item &item) const
{
    if (item.hidden || item.locked) return false;
    for (auto group=m_groups.constFind(item.group); group!=m_groups.cend(); group=m_groups.constFind(group->parent))
        if (group->hidden || group->locked) return false;
    return true;
}

QString Document::outerGroup(const QString &id) const
{
    QString group=layerParent(id);
    if (group.isEmpty()) return id;
    for (auto parent=layerParent(group); !parent.isEmpty(); parent=layerParent(group))
        group=parent;
    return group;
}

QStringList Document::layerItems(const QString &id) const
{
    if (!m_groups.contains(id)) return find(id) ? QStringList{id} : QStringList{};
    QStringList result;
    QVector<QString> pending{id};
    while (!pending.isEmpty()) {
        const auto current=pending.takeLast();
        if (const auto children=m_layerOrder.constFind(current); children!=m_layerOrder.cend()) {
            for (auto child=children->crbegin(); child!=children->crend(); ++child)
                pending.append(*child);
        } else if (find(current)) result.append(current);
    }
    return result;
}

QVector<Document::LayerRow> Document::layerRows() const
{
    QHash<QString,const Item *> byId;
    byId.reserve(items.size());
    for (const auto &item:items) byId.insert(item.id,&item);
    QVector<LayerRow> result;
    std::function<bool(const QString &,int,bool,bool)> visit=[&](const QString &parent,int depth,bool hidden,bool locked) {
        bool allSelected=true, hasChildren=false;
        const auto children=m_layerOrder.constFind(parent);
        if (children==m_layerOrder.cend()) return false;
        for (const auto &id:*children) {
            const auto at=result.size();
            if (const auto group=m_groups.constFind(id); group!=m_groups.cend()) {
                result.append({id,parent,group->name,{},depth,true,group->expanded,false,
                               group->hidden,group->locked,hidden||group->hidden,locked||group->locked});
                const bool inherited=visit(id,depth+1,hidden||group->hidden,locked||group->locked);
                result[at].selected=m_layerSelection.isEmpty()?inherited:m_layerSelection.contains(id);
            } else if (const auto *item=byId.value(id)) {
                result.append({id,parent,item->label(),kindName(item->kind),depth,false,false,
                               m_layerSelection.isEmpty()?item->selected:m_layerSelection.contains(id),
                               item->hidden,item->locked,hidden||item->hidden,locked||item->locked});
            } else continue;
            allSelected &= result.at(at).selected;
            hasChildren=true;
        }
        return hasChildren && allSelected;
    };
    visit({},0,false,false);
    return result;
}

void Document::selectLayers(const QStringList &ids)
{
    const QSet<QString> requested(ids.cbegin(),ids.cend());
    QStringList selectedItems;
    QSet<QString> valid;
    for (const auto &id:ids)
        if (m_groups.contains(id)) valid.insert(id);
    for (const auto &item:items) {
        if (requested.contains(item.id)) {
            selectedItems.append(item.id);
            valid.insert(item.id);
            continue;
        }
        for (auto parent=m_groups.constFind(item.group); parent!=m_groups.cend(); parent=m_groups.constFind(parent->parent)) {
            if (!requested.contains(parent.key())) continue;
            selectedItems.append(item.id);
            break;
        }
    }
    // Preserve the layer targets for inspection, but never edit a partial selection.
    for (const auto &item:items) {
        if (!item.locked && item.group.isEmpty()) continue;
        bool targeted=requested.contains(item.id), locked=item.locked;
        for (auto group=m_groups.constFind(item.group);group!=m_groups.cend();group=m_groups.constFind(group->parent)) {
            targeted |= requested.contains(group.key());
            locked |= group->locked;
        }
        if (targeted && locked) {
            selectedItems.clear();
            break;
        }
    }
    setSelection(selectedItems);
    if (!ids.isEmpty() && selection.contains(ids.last())) m_lastSelected=ids.last();
    m_layerSelection=std::move(valid);
}

void Document::refreshLayerSelection()
{
    if (!m_layerSelection.isEmpty()) {
        selectLayers(m_layerSelection.values());
    } else {
        setSelection(selection.values());
    }
}

QStringList Document::selectedLayers(const QStringList &ids) const
{
    const auto explicitIds=ids.isEmpty()?m_layerSelection:QSet<QString>(ids.cbegin(),ids.cend());
    QStringList result;
    QSet<QString> included;
    for (const auto &row:layerRows()) {
        if (!(explicitIds.isEmpty()?row.selected:explicitIds.contains(row.id))) continue;
        auto parent=row.parent;
        while (!parent.isEmpty() && !included.contains(parent)) parent=layerParent(parent);
        if (!parent.isEmpty()) continue;
        result.append(row.id);
        included.insert(row.id);
    }
    return result;
}

QString Document::newGroupName() const
{
    QSet<QString> names;
    for (const auto &group:m_groups) names.insert(group.name);
    int number=1;
    while (names.contains(QStringLiteral("组 %1").arg(number))) ++number;
    return QStringLiteral("组 %1").arg(number);
}

QStringList Document::groupSelected()
{
    const auto ids=selectedLayers({});
    if (ids.size()<2) return {};
    const auto firstParent=layerParent(ids.first());
    const bool sameParent=std::all_of(ids.cbegin(),ids.cend(),[&](const QString &id){return layerParent(id)==firstParent;});
    const auto parent=sameParent?firstParent:QString{};
    const auto first=sameParent?ids.first():outerGroup(ids.first());
    const auto group=QStringLiteral("g-")+QUuid::createUuid().toString(QUuid::WithoutBraces);
    auto &siblings=m_layerOrder[parent];
    siblings.insert(siblings.indexOf(first),group);
    m_groups.insert(group,{newGroupName(),parent});
    for (const auto &id:ids) {
        m_layerOrder[layerParent(id)].removeAll(id);
        if (auto *item=find(id)) item->group=group;
        else m_groups[id].parent=group;
    }
    m_layerOrder[group]=ids;
    syncLayerOrder();
    selectLayers({group});
    const auto leaves=layerItems(group);
    return leaves.isEmpty()?ids:leaves;
}

QString Document::ungroupSelected()
{
    QStringList groups;
    for (const auto &id:selectedLayers({})) {
        const auto group=m_groups.contains(id)?id:layerParent(id);
        if (!group.isEmpty() && !groups.contains(group)) groups.append(group);
    }
    if (groups.isEmpty()) return {};
    const auto previouslySelected=selection.values();
    for (const auto &group:groups) {
        if (!m_groups.contains(group)) continue;
        const auto parent=layerParent(group);
        const auto children=m_layerOrder.take(group);
        auto &siblings=m_layerOrder[parent];
        auto at=siblings.indexOf(group);
        siblings.removeAt(at);
        for (const auto &child:children) {
            siblings.insert(at++,child);
            if (auto *item=find(child)) item->group=parent;
            else m_groups[child].parent=parent;
        }
        m_groups.remove(group);
    }
    syncLayerOrder();
    setSelection(previouslySelected);
    return groups.first();
}

bool Document::setLayerFlag(const QString &id,const QString &flag,bool value)
{
    if (flag!="hidden" && flag!="locked" && flag!="expanded") return false;
    bool modified=false;
    const auto apply=[&](bool &field) {
        if (field!=value) { field=value; modified=true; }
    };
    for (auto group=m_groups.begin();group!=m_groups.end();++group) {
        if (!id.isEmpty() && id!=group.key()) continue;
        if (flag=="hidden") apply(group->hidden);
        else if (flag=="locked") apply(group->locked);
        else apply(group->expanded);
    }
    if (flag!="expanded") {
        for (auto &item:items) {
            if (!id.isEmpty() && id!=item.id) continue;
            apply(flag=="hidden"?item.hidden:item.locked);
        }
        if (modified) refreshLayerSelection();
    }
    return modified;
}

bool Document::renameLayer(const QString &id,const QString &name)
{
    if (name.isEmpty() || name.size()>160) return false;
    if (auto *item=find(id)) item->name=name;
    else if (auto group=m_groups.find(id); group!=m_groups.end()) group->name=name;
    else return false;
    return true;
}

bool Document::moveLayer(const QString &id,const QString &target,const QString &placement)
{
    const bool root=placement=="root";
    const bool into=placement=="into";
    if ((!root && !into && placement!="before" && placement!="after") ||
        (!m_groups.contains(id) && !find(id)) ||
        (into && !m_groups.contains(target)) ||
        (!root && !into && !m_groups.contains(target) && !find(target))) return false;
    for (auto node=target; !node.isEmpty(); node=layerParent(node))
        if (node==id) return false;
    const auto from=layerParent(id);
    const auto to=root?QString{}:into?target:layerParent(target);
    m_layerOrder[from].removeAll(id);
    auto &siblings=m_layerOrder[to];
    const auto at=root?siblings.size():into?0:siblings.indexOf(target)+(placement=="after");
    siblings.insert(at,id);
    if (auto *item=find(id)) item->group=to;
    else m_groups[id].parent=to;
    if (into) m_groups[target].expanded=true;
    syncLayerOrder();
    refreshLayerSelection();
    return true;
}

bool Document::removeLayers(const QStringList &ids)
{
    if (ids.isEmpty() || std::any_of(ids.cbegin(),ids.cend(),[&](const QString &id){return !hasLayer(id);}))
        return false;
    QSet<QString> removed;
    auto pending=ids;
    while (!pending.isEmpty()) {
        const auto id=pending.takeLast();
        if (removed.contains(id)) continue;
        removed.insert(id);
        if (const auto children=m_layerOrder.constFind(id); children!=m_layerOrder.cend())
            pending.append(*children);
    }
    for (const auto &id:removed) {
        m_groups.remove(id);
        m_layerOrder.remove(id);
        selection.remove(id);
        m_layerSelection.remove(id);
    }
    for (auto &siblings:m_layerOrder)
        siblings.removeIf([&](const QString &id){return removed.contains(id);});
    items.removeIf([&](const Item &item){return removed.contains(item.id);});
    refreshZ();
    return true;
}

void Document::setItemGroup(const QString &id,const QString &group)
{
    auto *item=find(id);
    if (!item || item->group==group || (group==id || find(group))) return;
    m_layerOrder[item->group].removeAll(id);
    if (!group.isEmpty() && !m_groups.contains(group)) {
        m_groups.insert(group,{newGroupName(),{}});
        m_layerOrder[QString{}].prepend(group);
        m_layerOrder[group]={};
    }
    item->group=group;
    m_layerOrder[group].prepend(id);
    syncLayerOrder();
    refreshLayerSelection();
}

QStringList Document::copySelectedFrom(const Document &source,QPointF offset)
{
    QVector<Item> copies;
    for (const auto &item:source.items)
        if (item.selected) copies.append(item);
    QStringList ids;
    if (copies.isEmpty()) return ids;
    QHash<QString,QString> cloned;
    std::function<QString(const QString &)> cloneGroup=[&](const QString &sourceId) -> QString {
        if (sourceId.isEmpty()) return {};
        if (cloned.contains(sourceId)) return cloned.value(sourceId);
        auto group=source.m_groups.value(sourceId);
        group.parent=cloneGroup(group.parent);
        const auto id=QStringLiteral("g-")+QUuid::createUuid().toString(QUuid::WithoutBraces);
        cloned.insert(sourceId,id);
        m_groups.insert(id,group);
        m_layerOrder[group.parent].prepend(id);
        return id;
    };
    for (auto &copy:copies) {
        copy.id=nextId();
        copy.group=cloneGroup(copy.group);
        copy.pos+=offset;
        copy.selected=false;
        ids.append(copy.id);
        m_layerOrder[copy.group].prepend(copy.id);
        items.append(std::move(copy));
    }
    syncLayerOrder();
    setSelection(ids);
    return ids;
}

void Document::restackLayers(const QStringList &ids,const QString &mode)
{
    const auto ordered=selectedLayers(ids);
    const QSet<QString> selected(ordered.cbegin(),ordered.cend());
    if (selected.isEmpty()) return;
    for (auto &siblings:m_layerOrder) {
        if (mode=="front" || mode=="back") {
            std::stable_partition(siblings.begin(),siblings.end(),[&](const QString &id){
                return selected.contains(id)==(mode=="front");
            });
        } else if (mode=="up") {
            for (qsizetype i=1;i<siblings.size();++i)
                if (selected.contains(siblings.at(i)) && !selected.contains(siblings.at(i-1)))
                    siblings.swapItemsAt(i,i-1);
        } else {
            for (qsizetype i=siblings.size()-1;i>0;--i)
                if (selected.contains(siblings.at(i-1)) && !selected.contains(siblings.at(i)))
                    siblings.swapItemsAt(i,i-1);
        }
    }
    syncLayerOrder();
}

void Document::syncLayerOrder()
{
    QHash<QString,qsizetype> indices;
    for (qsizetype i=0;i<items.size();++i) indices.insert(items.at(i).id,i);
    QVector<Item> ordered;
    ordered.reserve(items.size());
    std::function<void(const QString &)> visit=[&](const QString &parent) {
        const auto children=m_layerOrder.constFind(parent);
        if (children==m_layerOrder.cend()) return;
        for (auto child=children->crbegin();child!=children->crend();++child) {
            if (m_groups.contains(*child)) visit(*child);
            else if (indices.contains(*child)) ordered.append(std::move(items[indices.value(*child)]));
        }
    };
    visit({});
    items=std::move(ordered);
    refreshZ();
}

void Document::writeLayers(QJsonObject &object) const
{
    if (m_groups.isEmpty()) return;
    QJsonObject groups, order;
    for (auto group=m_groups.cbegin();group!=m_groups.cend();++group)
        groups[group.key()]=QJsonObject{{"name",group->name},{"parent",group->parent},
            {"hidden",group->hidden},{"locked",group->locked},{"expanded",group->expanded}};
    for (auto entry=m_layerOrder.cbegin();entry!=m_layerOrder.cend();++entry)
        order[entry.key()]=QJsonArray::fromStringList(entry.value());
    object["groups"]=groups;
    object["layerOrder"]=order;
}

void Document::readLayers(const QJsonObject &object)
{
    m_groups.clear();
    m_layerOrder.clear();
    m_layerSelection.clear();
    QHash<QString,QString> itemParents;
    QSet<QString> itemIds;
    for (const auto &item:items) itemIds.insert(item.id);
    const auto groups=object.value("groups").toObject();
    for (auto group=groups.begin();group!=groups.end();++group) {
        if (group.key().isEmpty() || itemIds.contains(group.key()) || !group.value().isObject()) continue;
        const auto info=group.value().toObject();
        m_groups[group.key()]={info.value("name").toString(QStringLiteral("组")),info.value("parent").toString(),
            info.value("hidden").toBool(),info.value("locked").toBool(),info.value("expanded").toBool(true)};
    }
    for (auto group=m_groups.begin();group!=m_groups.end();++group) {
        QSet<QString> visited{group.key()};
        for (auto parent=group->parent;!parent.isEmpty();parent=m_groups.value(parent).parent) {
            if (!m_groups.contains(parent) || visited.contains(parent)) { group->parent.clear();break; }
            visited.insert(parent);
        }
    }
    for (auto item=items.rbegin();item!=items.rend();++item) {
        if (item->group.isEmpty()) continue;
        if (itemIds.contains(item->group)) item->group.clear();
        else if (!m_groups.contains(item->group)) m_groups.insert(item->group,{newGroupName(),{}});
        itemParents.insert(item->id,item->group);
    }
    const auto order=object.value("layerOrder").toObject();
    QSet<QString> seen;
    for (auto parent=order.begin();parent!=order.end();++parent) {
        if (!parent.key().isEmpty() && !m_groups.contains(parent.key())) continue;
        for (const auto &value:parent.value().toArray()) {
            const auto id=value.toString();
            const auto group=m_groups.constFind(id);
            const auto actualParent=group!=m_groups.cend()?group->parent:itemParents.value(id);
            if (!id.isEmpty() && !seen.contains(id) && (group!=m_groups.cend()||itemIds.contains(id)) && actualParent==parent.key()) {
                m_layerOrder[parent.key()].append(id);
                seen.insert(id);
            }
        }
    }
    const auto append=[&](const QString &parent,const QString &id) {
        if (!seen.contains(id)) { m_layerOrder[parent].append(id);seen.insert(id); }
    };
    for (auto item=items.crbegin();item!=items.crend();++item) {
        if (!item->group.isEmpty()) append(layerParent(item->group),item->group);
        append(item->group,item->id);
    }
    for (auto group=m_groups.cbegin();group!=m_groups.cend();++group) {
        append(group->parent,group.key());
        if (!m_layerOrder.contains(group.key())) m_layerOrder.insert(group.key(),{});
    }
    refreshLayerSelection();
}

} // namespace trace

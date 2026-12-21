#pragma once

class GameObject;
class PlayLayer;

namespace afterdav::bismuth::light {

void prepare(PlayLayer* layer);
void apply(PlayLayer* layer);
void restore();
void release();
void releaseOwner(PlayLayer* layer);
void tick(PlayLayer* layer);
bool hidden(GameObject* object);
bool quiet(GameObject* object);
void settle(GameObject* object);
void collected(GameObject* object);

}

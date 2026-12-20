#pragma once

namespace cocos2d {
class CCNode;
class CCGLProgram;
}

namespace afterdav::shadow {

bool on();
void set(bool enabled);
cocos2d::CCGLProgram* program();
bool ownsObjectBatchNode(cocos2d::CCNode* node);
bool ownsGroundNode(cocos2d::CCNode* node);
void invalidate();
void paint();
void countDraw(bool ground);
unsigned objectDraws();
unsigned groundDraws();

}

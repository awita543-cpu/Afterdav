#pragma once

namespace cocos2d {
class CCNode;
class CCSprite;
class CCGLProgram;
}

namespace afterdav::shadow {

bool on();
void set(bool enabled);
cocos2d::CCGLProgram* program();
unsigned kindOf(cocos2d::CCNode* node);
unsigned spriteKind(cocos2d::CCSprite* sprite);
void invalidate();
void paint();
void countDraw(bool ground);
unsigned objectDraws();
unsigned groundDraws();

}

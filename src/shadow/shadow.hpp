#pragma once

namespace cocos2d {
class CCGLProgram;
}

namespace afterdav::shadow {

bool on();
void set(bool enabled);
cocos2d::CCGLProgram* program();
void invalidate();
void paint();

}

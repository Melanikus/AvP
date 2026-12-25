// Copyright (C) 2010 Barry Duncan. All Rights Reserved.
// The original author of this code can be contacted at: bduncan22@hotmail.com

// Redistribution and use in source and binary forms, with or without
// modification, are permitted provided that the following conditions are met:
//
// 1. Redistributions of source code must retain the above copyright notice,
//    this list of conditions and the following disclaimer.
//
// 2. Redistributions in binary form must reproduce the above copyright notice,
//    this list of conditions and the following disclaimer in the documentation
//    and/or other materials provided with the distribution.
//
// THIS SOFTWARE IS PROVIDED ``AS IS'' AND ANY EXPRESS OR IMPLIED WARRANTIES,
// INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND
// FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE
// DEVELOPERS AND CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
// SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
// PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS;
// OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
// WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
// OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
// ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

#ifndef _onscreenKeyboard_h_
#define _onscreenKeyboard_h_

// A key the on-screen keyboard gives: a letter typed (asciiCode), or a key such as Enter or Backspace (keyCode); 0 for none.
struct KEYPRESS
{
	char asciiCode;
	char keyCode;
};

void Osk_Draw();   // draws the keyboard while it is up (switched off: does nothing)
bool Osk_IsActive();   // whether the keyboard is up (never: it is switched off)
void Osk_MoveLeft();   // moves the selection one key left
void Osk_MoveRight();   // moves the selection one key right
void Osk_MoveUp();   // moves the selection one row up
void Osk_MoveDown();   // moves the selection one row down
void Osk_Activate();   // puts the keyboard up (switched off: does nothing)
void Osk_Deactivate();   // takes the keyboard down (switched off: does nothing)
KEYPRESS Osk_HandleKeypress();   // the key the selected key stands for

#endif

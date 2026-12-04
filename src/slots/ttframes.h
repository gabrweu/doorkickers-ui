// A frame on each of Trooper Toolbox's slots while its pages are merged (ttmerge.cpp): TT paints its main page's slot
// frames into its background, so the slots moved over from the second page have none.
#pragma once

// The pages are merged (every TtMerge_Apply, after the merged slots got their main-page size): frames the slots (once
// per GUI), then keeps the frames shown. inventory is TT's #inventory_panel. Does nothing if anything it needs is missing.
void TtFrames_Apply(void* inventory);
// The merge was switched off: our frames hidden.
void TtFrames_Remove();
// After slots.cpp hid or showed slots, or the merge changed: a slot hidden for having no options gets a faint empty box
// in the frame TT baked into its background there (merged or not; set up once per GUI). Quiet without TT.
void TtFrames_UpdateEmpty();
// The game reloaded its GUI: forgets the old items.
void TtFrames_OnGuiLoaded();

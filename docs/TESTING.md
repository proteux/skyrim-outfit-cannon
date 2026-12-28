# In-game testing

Tick these off before a release. Parts A, B and F matter most: they cover the code that can destroy a player's items.

## Setup

1. Quit Skyrim and run `make live`.
2. Load a save you can throw away.
3. Check the first line of `Documents/My Games/Skyrim Special Edition/SKSE/OutfitCannon.log`. It should show the version in `VERSION` and `(debug logging ON)`.

For parts A and B you also need:

- New Day New Duds (NDND) **disabled**. With it enabled, the chest keeps its contents and nothing is asked.
- A follower stored in Nether's Follower Framework (NFF), standing near you and out of combat.
- That follower has had a standard, town and home outfit created through dialogue.
- Access to that follower's Normal, Town and Home outfit chests.

Choose the chest with the Normal / Town / Home buttons above the outfit panel. The composer starts on the type they are wearing. Choosing another shows the outfit stored in that chest, so check it before each Apply.

## A. NFF chest confirmation

Stay out of towns and houses until A12, so the follower is wearing their Normal outfit. Apply only changes their clothes for the type they are wearing.

- [ ] **A1. Empty chest.** Empty the Normal chest. Compose an outfit and Apply.
  - Nothing is asked. The follower wears the outfit and its pieces are in the chest.
- [ ] **A2. Same outfit.** Apply the same outfit again.
  - Nothing is asked, and the chest has no duplicates.
- [ ] **A3. Other items.** Put 3 unrelated items in the chest, including an enchanted one. Change the outfit and Apply.
  - You are asked, with the right follower and chest named. The count is the 3 items plus any pieces of the old outfit that the new one doesn't use.
- [ ] **A4. Cancel.** Choose **Cancel**.
  - The chest and the follower's worn outfit are unchanged. Your edits are still in the composer.
- [ ] **A5. Keep a Copy.** Apply again and choose **Keep a Copy**.
  - The follower wears the new outfit and the chest holds only its pieces. The other items are in your inventory, and the enchanted one still has its enchantment.
- [ ] **A5b. Destroy.** Put unrelated items back in the chest, Apply again and choose **Destroy**.
  - The follower wears the new outfit and the chest holds only its pieces. Nothing is added to your inventory.
- [ ] **A6. Switch chest.** Add an unrelated item, Apply to get the question, then switch to Town.
  - The question goes away. Neither chest changes.
- [ ] **A7. Edit the outfit.** Get the question again, then change a slot.
  - The question goes away and the chest is unchanged.
- [ ] **A8. Close the window.** Get the question again, close the composer, then reopen it on the same follower.
  - The question is gone and the chest is unchanged.
- [ ] **A9. Your own copy of a piece.** Put an enchanted or tempered copy of an armor in the chest, then Apply an outfit that uses that armor.
  - Your copy is still in the chest.
- [ ] **A10. Cannon spell, Cancel.** With an unrelated item in the Normal chest, cast Outfit Vacuum on someone, then Outfit Cannon on the follower. Choose **Cancel**.
  - A Skyrim message box asks, with the right count. Nothing changes, and you see "Outfit not applied".
- [ ] **A11. Cannon spell, apply.** Cast Outfit Cannon again and choose **Keep a Copy**. Repeat with another unrelated item and **Destroy**.
  - Both times the follower wears the outfit and the chest holds only its pieces. Only **Keep a Copy** gives you the other items.
- [ ] **A12. Other chests.** Repeat A3 to A5 with Town, then Home.
  - Only the chosen chest changes.

## B. Combat

- [ ] With an unrelated item in the chest, get the follower into a fight and Apply to the type they are wearing.
  - You see "Can't change their outfit during combat". Nothing is asked and the chest is unchanged.

## C. NFF with NDND

- [ ] Enable NDND, put unrelated items in the chest, then Apply to a favorite.
  - The favorites appear under the Normal / Town / Home buttons.
  - Nothing is asked. The extra items are kept, and the favorite and today's pick are saved.
- [ ] **Delete a favorite.** With three favorites, select #3, right-click #1, choose **Delete favorite...**, then **Cancel**. Repeat and choose **Delete**.
  - Nothing changes on **Cancel**. After **Delete**, the old #2 and #3 are now #1 and #2, and #2 is selected. The follower's clothes, the chest and your unapplied changes stay as they were.
- [ ] Select a favorite, delete it, then look at the strip.
  - **Empty** is selected, so Apply adds a new favorite instead of replacing one.
- [ ] With three favorites, Apply #2, delete #1, close the editor and use NDND's **It's a New Day!**
  - They change into the old #3. It isn't skipped.
- [ ] Delete the only favorite.
  - The strip shows only **Empty** (and **Randomize**), and **It's a New Day!** still works.

## D. NFF follower with no outfit yet

- [ ] Recruit a follower, don't create an NFF outfit, and open the editor on them.
  - A line under the target bar says to talk to them and create an outfit first.
- [ ] Create one through their dialogue and open the editor again.
  - The line is gone.
- [ ] With only a standard outfit created, open the editor on them inside a player house.
  - Normal is selected. Town and Home are greyed out, and hovering them says why and how to create one.
- [ ] Create a town outfit through dialogue and open the editor again.
  - Town can now be chosen. Home is still greyed out.
- [ ] Put different clothes in the Normal and Town chests through NFF. Stand in a town and open the editor, once with the spell and once by picking them from the target list.
  - Town is selected both times. Choosing Normal shows the Normal clothes, and choosing Town shows the Town clothes again.
- [ ] Change a piece on Town without applying, choose Normal, then choose Town again.
  - The change is still there, and neither chest has changed.
- [ ] In town, while they wear their Town outfit, choose Normal, change a piece and Apply.
  - They keep wearing the Town outfit, and the footer says it was saved to Normal. Leave town: they change into the new Normal outfit.
- [ ] Still in town, cast Outfit Cannon on them.
  - They put the outfit on straight away. It is saved to Normal.
- [ ] Empty the Normal chest and choose Normal.
  - The preview is undressed, and the footer says the chest has no clothing in it.
- [ ] On a follower with only a town outfit, cast Outfit Cannon.
  - A message says they have no Normal outfit, and nothing changes.
- [ ] Open the editor on an ordinary NPC.
  - The line isn't shown, and neither are the Normal / Town / Home buttons.

## E. Other targets

- [ ] **Ordinary NPC.** Apply an outfit, save and reload, then leave the area and come back.
  - The outfit stays on. **Release** puts their default outfit back.
- [ ] **Mannequin.** Cast Vacuum on someone, then Cannon on the mannequin. Leave the cell and come back.
  - The outfit stays on and nothing is added to your inventory.
- [ ] **Cell reset.** Apply to an NPC, wait 10 in-game days elsewhere, then go back. Repeat with 30 days.
  - The outfit stays on.
- [ ] **Copy Items.** Compose an outfit with a piece that covers several slots, then click **Copy Items**.
  - You get one of each piece, and the footer count matches. The NPC's clothes don't change. With nothing in the outfit, the button is greyed out.
- [ ] **Randomize off.** In the NDND MCM, turn off the outfit type a follower is wearing, then open the editor on them.
  - **Randomize** is greyed out and its tooltip says why. Turn the type on and reopen the editor: the button works.
- [ ] **No optional mods.** Disable NFF and NDND, then repeat the ordinary NPC test.
  - It works the same, with no Normal / Town / Home buttons.

## F. My inventory

Use a tempered or enchanted piece so you can tell it from a copy. Tick **My inventory** above the source list.

- [ ] **Filter.** Compare the list with your inventory, in one slot and in **Any**.
  - Only armor you're carrying is listed. Quest items aren't. Unticking it brings the full catalog back.
- [ ] **Favorites.** Favorite a piece you have one of, then tick and untick **Show favorited**.
  - It is listed only while the box is ticked. The box only shows while **My inventory** is ticked.
- [ ] **Favorite and spare.** Favorite one of two copies, wear the other, and give the piece with **Show favorited** off.
  - The piece is listed. The worn copy goes and you keep the favorite.
- [ ] **Cancel.** Pick a piece, then **Cancel**.
  - It is still in your inventory.
- [ ] **Ordinary NPC.** Pick a piece and Apply, then Apply again without changes.
  - The outfit panel said "1 from your inventory" before the first Apply. The piece leaves your inventory once, and the second Apply takes nothing.
- [ ] **Swap and Release.** Replace that piece and Apply. Give it again, save, reload, then **Release**.
  - Both times the same piece comes back to you, still tempered or enchanted.
- [ ] **Several copies.** Carry a plain copy and a tempered one, wear the tempered one, and give the piece.
  - The plain one goes. Give it again: the tempered one is taken off you and goes.
- [ ] **Mannequin.** Give a piece, then change a different slot and Apply. Then replace the piece and Apply.
  - After the first Apply it is still on the mannequin and you have no extra copy. After the second it is back in your inventory.
- [ ] **Close quickly.** Give a mannequin a piece and close the editor straight after Apply.
  - The piece still leaves your inventory.
- [ ] **NFF chest.** With NDND disabled and an unrelated item in the chest, give a follower a piece. Choose **Cancel**, then Apply again and choose **Keep a Copy**.
  - Nothing moves on **Cancel**. After **Keep a Copy** your piece is in the chest and not in your inventory.
- [ ] **Switch type.** Pick a piece on Normal, choose Town, go back to Normal and Apply.
  - The piece leaves your inventory.
- [ ] **Filter off.** Untick **My inventory**, pick something you own and Apply.
  - Your own item stays in your inventory.

## G. Release zip

- [ ] Run `make package`, remove the `make live` files with `make uninstall-live`, and install the zip with your mod manager.
  - The first log line has no `(debug logging ON)`, and the log has no `[debug]` lines.

## H. Preview clones and saves

- [ ] **Mannequin.** With Hylios Female Mannequins, open the editor on a house mannequin.
  - The clone looks like the mannequin you picked.
- [ ] **Generated NPC.** Open the editor on a guard or bandit.
  - The clone has the same face and race.
- [ ] **Delete.** Cancel, then wait 10 seconds.
  - The log says `deleted copy ... (saved as deleted: true)`.
- [ ] **Save with the editor open.** Preview a mannequin, make a save from the console (`save clonetest`), restart the game and load it.
  - It loads. The log says how many clones are on record, and no clone is left standing.

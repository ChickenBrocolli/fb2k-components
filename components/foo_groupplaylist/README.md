# GroupPlaylist

**English** · [한국어](README.ko.md) · Part of [fb2k-components](../../README.md)

A playlist view for foobar2000 64-bit. It groups the tracks of a playlist, for example by album, with the cover and an information column beside each group. Disc labels (`Disc 1`, `Disc 2`) can split a group further.

![GroupPlaylist with the Album / Disc preset](screenshots/overview.png)

*Four albums in the Album / Disc preset: one folder with one artist; a main folder with Disc 1 and Disc 2 subfolders; an album whose bonus tracks have a higher sample rate, so they get a cover block of their own; and an album with three artists, one cover block each.*

GroupPlaylist is a 64-bit alternative to SimPlaylist. It is a new program written from scratch and is not affiliated with the author of SimPlaylist.

- Groups and labels made from title formatting patterns, with ready-made presets (Album, Album / Disc, Artist / Cover / Album and others), or no grouping at all
- A preset editor with a live preview: build each line by dragging fields, or type the pattern as code
- Track count, total length, average bitrate, total size and total plays of a group, in its header, labels or cover text
- 23 built-in columns plus your own columns
- Star ratings you click and a play count column, kept by the Playback Statistics component (ratings can go in the file tags too)
- Likes: a heart you click in the Like column
- Smooth scrolling that glides like a flicked list, with presets you can fine-tune
- Follows the Default UI colours, fonts and dark mode
- Colour emoji in titles and tags; covers in WebP and any other format Windows can open, with transparency kept
- Settings export and import, for a backup or another computer
- English and Korean

## Screenshots

| Preset editor (**Edit...** on the Groups page, or right-click the text beside a cover) |
|---|
| ![Preset editor: a live preview of the playlist on the left, the header line open with its fields and right end on the right, and the fields to drag below](screenshots/preset-editor.png) |

| Dark mode | Artist / Cover / Album preset |
|---|---|
| ![Dark mode](screenshots/overview-dark.png) | ![Artist / Cover / Album preset: artist headers, album and disc labels](screenshots/artist-preset.png) |

| Panel menu (right-click a column title) | Preferences > Tools > GroupPlaylist |
|---|---|
| ![Panel menu with the Groups submenu](screenshots/header-menu.png) | ![Settings page](screenshots/settings.png) |

| Preferences > Tools > GroupPlaylist > Scrolling |
|---|
| ![Scrolling page: presets and the five numbers of the glide](screenshots/scrolling.png) |

The albums in the screenshots are made up: `tools\make-screenshot-tracks.ps1` writes them.

## Requirements

- foobar2000 v2.0 or newer, **64-bit**. Tested with foobar2000 v2.26.3 on Windows 11, at 100% and 150% display scaling.
- Version 0.13.0 is 64-bit only. The trial 32-bit build in 0.12.0, for foobar2000 v2.x 32-bit, is still available to download. It has only had a quick check. For now, the 32-bit build will be updated only with stable releases.
- Default User Interface. Columns UI is not supported.

## Install

1. Download `foo_groupplaylist-<version>.fb2k-component` from the [Releases](https://github.com/ChickenBrocolli/fb2k-components/releases) page.
2. In foobar2000, open **File > Preferences > Components**.
3. Click **Install...** and choose the downloaded file.
4. foobar2000 shows the license. Click **Accept**.
5. Click **Apply**, then **OK** to restart foobar2000.

**GroupPlaylist** then appears in the list of installed components.

To remove it, right-click it in the same list, choose **Remove**, and click **Apply**.

## Add the panel to your layout

1. Open **View > Layout > Enable layout editing mode**.
2. Right-click the panel that should become the playlist (for example the current playlist view) and choose **Replace UI Element...**. To add it next to other panels instead, right-click a splitter and choose **Add New UI Element...**.
3. Under **Playlist Views**, choose **GroupPlaylist**.
4. Open **View > Layout > Enable layout editing mode** again to leave editing mode.

## Using the panel

Right-click a **column title** to open the panel menu:

| Item | What it does |
|---|---|
| **Keep width** | Keeps the width of the column you clicked while **Auto-size columns** resizes the others. Dragging or double-clicking the column's own edge still changes it. The Rating and Like columns always keep their width. The setting applies in every panel. In a narrow panel the other columns shrink first; when they can shrink no more, a horizontal scroll bar appears. |
| **Columns** | Tick the columns to show. They are listed in the order set on the Columns preferences page. **Customize...** opens that page. When the column layout is remembered for each playlist, **Use default columns** puts this playlist back on the default columns, and **Set current as default** makes the columns you see the default. |
| **Groups** | Choose how this playlist is grouped. **Default**, with the name of the default preset beside it, follows the default; it is listed when the group preset is remembered for each playlist. **None** shows a plain track list. **Sort playlist by this preset** sorts the playlist in the preset's order. **Customize...** opens the Groups preferences page. |
| **Scrolling** | **Pin group headers** keeps the header of the group at the top of the panel while you scroll through it. **Smooth scrolling** is the other tick: the mouse wheel glides to a stop instead of jumping line by line. On by default. A precision touchpad scrolls as usual. Pick how it feels, **Default**, **Light**, **Heavy** or one of your own presets, and it takes effect at the next turn of the wheel. A dot marks the one in use, and they are greyed while smooth scrolling is off. Numbers you changed on the Scrolling page without saving them as a preset show as **Custom (unsaved)**; picking a preset leaves them behind. **Customize...** opens the Scrolling preferences page. |
| **Columns > Auto-size columns** | The columns fill the panel, so there is no horizontal scroll bar unless columns set to **Keep width** need more room than the panel has. The columns keep their proportions when the panel is resized, beside the cover and info columns, which keep their width. Dragging a column's edge pushes the columns beyond it, as books along a shelf: the nearest one gets narrower until its content just fits, then the next one, and the edge stops when nothing more can give without being cut. Dragging back gives the widths back. The edge catches for a moment each time a column is down to its content, and longer when nothing more can give. Pushed on past that, text columns are cut short with "…", the nearest first; stars and hearts never are. Double-clicking a column's right edge fits the column to its content, taking only the room the columns on its right have spare. Each panel has its own setting. It is on in a new panel; a panel set up with 0.9.0 keeps it off. |
| **Columns > Drag to reorder columns** | Drag column titles, the empty ones above the covers and the album text too, to put the columns in another order. While you drag, the column follows the mouse and the other columns slide aside, so you can see where it will land before you let go. A column starts to move once its title has been held for a moment or dragged a little way, so a click that slips a few pixels still sorts. Ctrl+Z undoes the latest change of the columns: a move, a width dragged or fitted with a double-click on a column edge, or a column shown or hidden. Ctrl+Y does it again. Once the playlist changes, Ctrl+Z undoes the playlist again. Choosing **Without animation** in the list next to it on the preferences page turns the sliding off; the columns then just change places. Turn it off once you like the order, so a click or a resize cannot move a column by accident; widths can still be dragged. On by default. Also on the preferences page. |

Other things you can do in the panel:

- Click an album cover to select the tracks under it. Double-click it to play them.
- Right-click a cover to reload it or open its folder. A group without a cover shows the picture set under *Preferences → Display → Album art → Stub image path*, or nothing while that path is empty. After changing the path, press F5 in the panel.
- Column, header, label and cover patterns take foobar2000's colour marks as the Default UI playlist does: `<text>` is dimmer and `>text<` brighter, up to three steps each way (`<<text>>`, `>>>text<<<`). A `<` or `>` inside quotes or in a tag stays as it is.
- Right-click the text beside a cover to choose its lines, such as year, codec or sample rate. The [preset editor](#preset-editor) opens at its **Cover** part.
- Point at a line beside a cover that is cut short, and it slides to show the rest.
- Right-click the tracks for **Play**, **Remove**, **Crop**, **Sort**, **Cut**, **Copy** and **Paste**, followed by the usual foobar2000 commands. **Sort** changes the order of the selected tracks only: by a title formatting pattern you type, at random, reversed, or by album, artist, file path, title or track number. **Edit > Undo** (Ctrl+Z) undoes these changes.
- Double-click a group header to play the group.
- Drag a group header or a disc label to move the whole group or disc. A group goes only between groups, a disc only between discs.
- Drag tracks onto another playlist's tab, wait for that playlist to open, and drop them in the panel to copy them there. Between two GroupPlaylist panels that show the same playlist, dragging moves the tracks. **Edit > Undo** (Ctrl+Z) undoes a drop.
- Click a column title to sort the playlist by that column, and click again to reverse. A small arrow on the title shows the direction for a few seconds, then fades out. Click the empty title above the covers, or pick a preset under **Groups** right after such a sort, to return to the preset's order. **Edit > Undo** (Ctrl+Z) undoes a sort.
- Hold **Ctrl** and turn the mouse wheel to make the covers larger or smaller, or drag the right edge of the empty title above the covers.
- Drag the empty title above the covers, or the one above the album text beside them, to move that column anywhere among the other columns, for example the covers to the right end. Each panel keeps its own order.
- On the playing track, click the **Duration** cell to switch between the time played and the time left.

## Settings

Open **File > Preferences > Tools > GroupPlaylist**. A change on this page shows in the panels at once, so you can try it out. **Apply** or **OK** saves it, and **Cancel** puts the saved settings back. **Language** and **Text rendering** change only on **Apply**.

- **Fonts**: your own fonts for the tracks and for the group headers. Without them the panel uses the Default UI playlist font.
- **Colours and sizes**: the group header and label text follow foobar2000's highlight colour (Default UI colours) unless you tick **Own header colour** or **Own label colour** and pick one; extra row height, cover size, and **Leave no empty space for groups without a cover** (off by default; when on, a group without a cover and without a stub image is only as tall as its info lines).
- **Language**: **Automatic** follows the Windows display language (Korean on Korean Windows, English otherwise). **English** and **한국어** choose one. After **Apply** the panel and the page change at once. Reopen Preferences to see the page names in the new language.
- **Text rendering**: **Automatic (recommended)** draws text with DirectWrite, which shows colour emoji, and switches to GDI when foobar2000 runs under Wine (Linux, or macOS through CrossOver and the like), where DirectWrite can crash and leave the column titles blank. **DirectWrite** and **GDI** choose one. GDI shows emoji in black and white. After **Apply** the panels change at once.
- **Behaviour**: remember the group preset, the scroll position and the column layout of each playlist (the column layout is off by default; when on, a column change stays with the playlist it was made in, and playlists never changed keep the panel's columns), sort by clicking a column title, drag column titles to reorder the columns (with or without animation), show or hide the column titles, dim text in brackets such as `(Remastered)`, and show the playing track in bold. Untick **Show column headers** to hide the row of column titles for a plainer look. The columns keep their widths and order. The panel menu opens from the column titles, so it is not available until you tick **Show column headers** again.
- **Settings file**: **Export settings...** saves every GroupPlaylist setting to a text file, and **Import settings...** loads one, for a backup or another computer. Per-playlist presets and scroll positions, ratings, and each panel's column layout are not in the file.

Four pages sit below it:

- **Columns**: the built-in columns and your own columns. A built-in column cannot be removed, but you can change its name, pattern and alignment, choose whether it appears in the menu, and put it back with **Restore default**. **Move up** and **Move down** put any column, built-in or your own, where you want it in the panel's Columns menu. The order of the columns a panel shows is set by dragging their titles. A column's text is a [title formatting](https://wiki.hydrogenaud.io/index.php?title=Foobar2000:Title_Formatting_Reference) pattern. It shows as chips: click a field or separator under it, or drag one in, drag chips to reorder them, and click a chip to change the text around it. The **{ }** button shows the same pattern as code. The preview shows the result for the focused track.
- **Ratings and likes**: where ratings are saved: **File tags** (the RATING tag), **Playback Statistics** (the default; the files are left alone; without that component ratings go to the file tags) or **Both**. And where likes are saved, a choice of their own because Playback Statistics has no likes: **GroupPlaylist store** (the default; the files are left alone), **File tags** (the LOVED tag) or **Both**. See [Ratings, likes and play history](#ratings-likes-and-play-history); both change on **Apply**. Filled stars take foobar2000's highlight colour, or a colour of your own with **Own star colour**. The hearts of the Like column are drawn as **Colour emoji** ❤️ (the default), in the **Star colour**, or in a colour you choose with **Own colour**.
- **Groups**: the presets, in the order of the **Groups** menu. Drag a row by its handle, or press Alt+↑ / Alt+↓, to move it. The **Playlists** column shows which playlists use each preset, with the current playlist in bold. **Edit...** opens the [preset editor](#preset-editor). **Use for this playlist** shows the preset in the current playlist. **Set as default** makes it the preset of every playlist that has not picked one of its own. **Add new** starts from a plain album preset, and **Add copy** from the selected one.
- **Scrolling**: pinned group headers and smooth scrolling (the same switches as in the panel menu), and how the wheel glides: **Default**, **Light** (stops at once, hardly speeds up), **Heavy** (glides long, speeds up a lot when you spin the wheel), or your own sets, made from five numbers. A change shows at once while you scroll; **Apply** keeps it. Once you change a number, the preset list shows **Custom (unsaved)** and offers an unused name such as "Custom preset 1"; **Save as new** keeps the numbers as a preset of their own, and **Overwrite** saves them into your preset they started from.

## Preset editor

Open it with **Edit...** on the Groups page, or by right-clicking the text beside a cover. The preview on the left shows the current playlist, or made-up albums on the **Samples** tab. Click a part of the preview to open its line. **OK** saves the preset at once; **Cancel** discards the changes.

A preset has three parts, plus a **Sort order** used by **Sort playlist by this preset**:

- **Header**: one or more lines above the group. Tracks with the same values make one group. The **Aa** button sets the size of a line, from 50 to 200%, and makes it bold.
- **Cover**: **One cover per** chooses which tracks share a cover, for example those of one album. Under it, tick the **Image** and the lines of text to show beside it. Untick the image for text only, or the lines for the image only. Each line can have a name, such as Year. The button beside a line chooses what happens when its value changes within a group: a new cover starts, or one cover lists every value. A hidden line does not split the covers.
- **Labels row**: small rows between the tracks, such as `Disc 2`. **Hide a label that is the same for the whole group, such as Disc 1** leaves out labels that tell nothing.

Every header line and every label line has a **Right end**, the text at the right edge, which you can change or turn off line by line. The first header line and the label lines show the track count and length there unless you change it. On a line you add it starts empty and turned off.

On the **Visual** tab a line is made of chips. Click a field or a separator to add it to the open line, or drag it where you want it. Click a chip to add text before or after it that shows only when the field has a value. **More fields...** lists every field with a short description. The **Code** tab shows the same lines as [title formatting](https://wiki.hydrogenaud.io/index.php?title=Foobar2000:Title_Formatting_Reference) patterns.

These fields give one value for a set of tracks: the whole group in a header, the tracks of one cover beside that cover, and the tracks under a label in a label row. They work only in presets, and are empty elsewhere:

| Field | Value |
|---|---|
| `%gp_tracks%` | track count with the word, such as `12 tracks` |
| `%gp_track_count%` | track count as a number |
| `%gp_length%` | total length |
| `%gp_bitrate%` | average bitrate in kbps, weighted by playing time |
| `%gp_size%` | total file size |
| `%gp_playcount%` | total plays; needs the Playback Statistics component |

## Ratings, likes and play history

Ratings and play history are the Playback Statistics component's (`foo_playcount`), as in foobar2000's other playlist views. GroupPlaylist shows them and sets ratings there, so every other component sees the same values. Likes, which Playback Statistics does not have, are kept by GroupPlaylist itself.

- The **Rating** column shows and sets the Playback Statistics rating. Click a star to rate the track; click the same star again, or the gap before the first star, to remove the rating. Without that component, ratings are read from and written to the files' RATING tags. To use the tags with Playback Statistics installed, choose **File tags** or **Both** on the **Ratings and likes** page. If you used an earlier GroupPlaylist that kept ratings in file tags, it goes on keeping them there.
- The **Played** column and the other play history fields need Playback Statistics. Without it they are empty.
- A like is a heart: click it in the **Like** column (shown in a new panel, and in the Columns menu). A like is separate from the rating.
- Likes are kept in GroupPlaylist's own store inside the foobar2000 profile, so the music files are left alone. With **File tags** or **Both** as the place for likes, they go in the files' LOVED tags. In the store, a track is known by its artist, album and title, so its like stays when the file is moved or renamed. Tracks with the same artist, album and title share it. A track without a title tag is known by its path.
- Likes already in the files (the LOVED tag) show until you change them in GroupPlaylist. After that the store's choice counts, even when you take the like away.
- GroupPlaylist 0.10.0 kept ratings and play counts in its own store. It no longer does: ratings given there do not show any more, and the fields `%gp_rating%`, `%gp_play_count%`, `%gp_first_played%`, `%gp_last_played%` and `%gp_added%` are gone. Use the Playback Statistics fields in their place.

The values can be used anywhere in foobar2000 (other columns, searches, autoplaylists, other components):

| Field | Value |
|---|---|
| `%rating%` | rating, 1 to 5 |
| `%play_count%` | number of plays |
| `%first_played%`, `%last_played%` | first and last played, as `YYYY-MM-DD hh:mm:ss` |
| `%added%` | when the track came into the library |
| `%gp_liked%` | 1 when the track is liked in GroupPlaylist's store; none when only the file's LOVED tag has the like |
| `%gp_liked_date%` | when the track was liked, from the same store; none for tracks liked before GroupPlaylist kept the date |

The first four rows are Playback Statistics fields; the last two are GroupPlaylist's.

To collect tracks by these values, make an autoplaylist in **Library > Search**: type a query, then choose **Create Autoplaylist** from the **...** button. Some queries:

| Autoplaylist | Query |
|---|---|
| Played more than 10 times | `%play_count% GREATER 10` |
| Played in the last year | `%last_played% DURING LAST 52 WEEKS` |
| Never played | `%play_count% MISSING` |
| Liked tracks | `%gp_liked% IS 1` (`LOVED IS 1` when likes are saved in file tags only) |
| Rated 4 stars or more | `%rating% GREATER 3` |

An autoplaylist updates when tracks change. A query on dates, such as the last year, is worked out again then or when foobar2000 starts, so a track can stay in it a little past the date until something changes.

## Known limitations

- Made for 64-bit foobar2000. The only 32-bit build is the trial one in 0.12.0. foobar2000 v1.x is not supported.
- foobar2000 draws at the display scaling of the main monitor. On a second monitor with a different scaling, Windows enlarges or shrinks the window, so it can look slightly blurred.
- Under Wine, the rating stars, the hearts and Chinese, Japanese or Korean text show as empty boxes until Wine has fonts for them. `winetricks cjkfonts` adds them (checked with Wine 11.0 on Ubuntu 24.04).

## License

GroupPlaylist is released under the [MIT License](../../LICENSE).

It is built with the foobar2000 SDK (Peter Pawlowski) and the Windows Template Library (Microsoft, WTL Team), and its smooth scrolling and its DirectWrite text drawing (with colour emoji) are adapted from [ui_helpers](https://github.com/reupen/ui_helpers) (Reupen Shah, BSD 3-Clause). Their licenses are in [THIRD-PARTY-NOTICES.txt](../../THIRD-PARTY-NOTICES.txt), which also ships inside the component file.

## Building from source

You need Visual Studio 2022 (or its Build Tools) with the C++ desktop workload.

1. Put the [foobar2000 SDK](https://www.foobar2000.org/SDK) in `foobar2000_SDK/` at the root of the repository.
2. Put the contents of the [WTL NuGet package](https://www.nuget.org/packages/wtl) (version 10) in `third_party/wtl/`.
3. From the root of the repository, run `tools\package.ps1` in PowerShell. It checks that every interface text has a Korean text, runs the unit tests, builds the Release DLL, and writes `dist\foo_groupplaylist-<version>.fb2k-component`. Add `-Win32` to put the 32-bit DLL in the package too.

param([string] $OutDir = (Join-Path (Split-Path -Parent $PSScriptRoot) 'testdata\variety'))

# A library of albums in many shapes, for trying GroupPlaylist by hand: discs in subfolders and in one folder,
# compilations, missing tags and art, covers of every shape, long and non-Latin names, brackets, very short and long tracks.
# WAV files with an ID3v2.3 chunk (UTF-16 text), which foobar2000 reads like the tags of any other file.
# Each folder is described in README.txt next to the albums.

$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing

function New-ToneBytes([int] $sampleRate, [double] $seconds, [double] $frequency) {
	$count = [int]($sampleRate * $seconds)
	$samples = New-Object byte[] ($count * 2)
	for ($i = 0; $i -lt $count; $i++) {
		$value = [int16](5000 * [math]::Sin(2 * [math]::PI * $frequency * $i / $sampleRate))
		[BitConverter]::GetBytes($value).CopyTo($samples, $i * 2)
	}
	return ,$samples
}

function New-Id3Frame([string] $id, [byte[]] $body) {
	$size = [BitConverter]::GetBytes([uint32]$body.Length)
	[array]::Reverse($size)
	return [Text.Encoding]::ASCII.GetBytes($id) + $size + [byte[]](0, 0) + $body
}

# Encoding 1: UTF-16 with a byte order mark, so Korean, Japanese and emoji survive.
function ConvertTo-Utf16([string] $text) { return [byte[]](0xFF, 0xFE) + [Text.Encoding]::Unicode.GetBytes($text) }

function New-TextFrame([string] $id, [string] $text) { return New-Id3Frame $id ([byte[]](@([byte]1) + (ConvertTo-Utf16 $text))) }

function New-UserFrame([string] $name, [string] $text) {
	return New-Id3Frame 'TXXX' ([byte[]](@([byte]1) + (ConvertTo-Utf16 $name) + [byte[]](0, 0) + (ConvertTo-Utf16 $text)))
}

function New-CommentFrame([string] $text) {
	return New-Id3Frame 'COMM' ([byte[]](@([byte]1) + [Text.Encoding]::ASCII.GetBytes('eng') + (ConvertTo-Utf16 '') + [byte[]](0, 0) + (ConvertTo-Utf16 $text)))
}

function New-PictureFrame([byte[]] $jpeg) {
	return New-Id3Frame 'APIC' ([byte[]](@([byte]0) + [Text.Encoding]::ASCII.GetBytes('image/jpeg') + [byte[]](0, 3, 0)) + $jpeg)
}

$frameIds = @{ Title = 'TIT2'; Artist = 'TPE1'; AlbumArtist = 'TPE2'; Album = 'TALB'; Year = 'TYER'; Track = 'TRCK'; Disc = 'TPOS'; Genre = 'TCON'; Composer = 'TCOM' }

function Write-Track([string] $path, [hashtable] $tags, [byte[]] $samples, [int] $rate, [int] $channels, [byte[]] $embeddedCover) {
	$frames = [byte[]]@()
	foreach ($key in $frameIds.Keys) {
		if ($tags.ContainsKey($key) -and "$($tags[$key])" -ne '') { $frames += New-TextFrame $frameIds[$key] "$($tags[$key])" }
	}
	if ($tags.Comment) { $frames += New-CommentFrame $tags.Comment }
	if ($tags.User) { foreach ($name in $tags.User.Keys) { $frames += New-UserFrame $name $tags.User[$name] } }
	if ($embeddedCover) { $frames += New-PictureFrame $embeddedCover }
	$n = $frames.Length
	$syncsafe = [byte[]]((($n -shr 21) -band 0x7F), (($n -shr 14) -band 0x7F), (($n -shr 7) -band 0x7F), ($n -band 0x7F))
	$tag = [Text.Encoding]::ASCII.GetBytes('ID3') + [byte[]](3, 0, 0) + $syncsafe + $frames
	if ($tag.Length % 2) { $tag += [byte]0 }
	$tagChunk = [Text.Encoding]::ASCII.GetBytes('id3 ') + [BitConverter]::GetBytes([uint32]$tag.Length) + $tag
	if ($channels -eq 2) {
		# Interleaved: each 16-bit sample once for the left channel and once for the right.
		$stereo = New-Object byte[] ($samples.Length * 2)
		for ($i = 0; $i -lt $samples.Length; $i += 2) {
			$stereo[2 * $i] = $samples[$i]; $stereo[2 * $i + 1] = $samples[$i + 1]
			$stereo[2 * $i + 2] = $samples[$i]; $stereo[2 * $i + 3] = $samples[$i + 1]
		}
		$samples = $stereo
	}
	$format = [BitConverter]::GetBytes([uint16]1) + [BitConverter]::GetBytes([uint16]$channels) +
		[BitConverter]::GetBytes([uint32]$rate) + [BitConverter]::GetBytes([uint32]($rate * 2 * $channels)) +
		[BitConverter]::GetBytes([uint16](2 * $channels)) + [BitConverter]::GetBytes([uint16]16)
	$body = [Text.Encoding]::ASCII.GetBytes('WAVE') +
		[Text.Encoding]::ASCII.GetBytes('fmt ') + [BitConverter]::GetBytes([uint32]$format.Length) + $format +
		$tagChunk +
		[Text.Encoding]::ASCII.GetBytes('data') + [BitConverter]::GetBytes([uint32]$samples.Length) + $samples
	[IO.File]::WriteAllBytes($path, [byte[]]([Text.Encoding]::ASCII.GetBytes('RIFF') + [BitConverter]::GetBytes([uint32]$body.Length) + $body))
}

function New-CoverBitmap([string] $label, [int] $hue, [int] $width, [int] $height, [bool] $transparent) {
	$bitmap = New-Object Drawing.Bitmap $width, $height
	$graphics = [Drawing.Graphics]::FromImage($bitmap)
	$color = [Drawing.Color]::FromArgb(255, [int](128 + 100 * [math]::Cos($hue * [math]::PI / 180)), [int](128 + 100 * [math]::Cos(($hue + 120) * [math]::PI / 180)), [int](128 + 100 * [math]::Cos(($hue + 240) * [math]::PI / 180)))
	if ($transparent) {
		$graphics.Clear([Drawing.Color]::Transparent)
		$graphics.FillEllipse((New-Object Drawing.SolidBrush $color), 0, 0, $width, $height)
	} else {
		$graphics.Clear($color)
	}
	$size = [math]::Max(8, [int]([math]::Min($width, $height) / 3))
	$font = New-Object Drawing.Font 'Arial', $size, ([Drawing.FontStyle]::Bold), ([Drawing.GraphicsUnit]::Pixel)
	$format = New-Object Drawing.StringFormat
	$format.Alignment = 'Center'; $format.LineAlignment = 'Center'
	$graphics.DrawString($label, $font, [Drawing.Brushes]::White, (New-Object Drawing.RectangleF 0, 0, $width, $height), $format)
	$graphics.Dispose()
	return $bitmap
}

function Save-Cover([string] $path, [hashtable] $cover, [string] $label, [int] $hue) {
	$bitmap = New-CoverBitmap $label $hue $cover.W $cover.H ([bool]$cover.Png)
	$bitmap.Save($path, $(if ($cover.Png) { [Drawing.Imaging.ImageFormat]::Png } else { [Drawing.Imaging.ImageFormat]::Jpeg }))
	$bitmap.Dispose()
}

function Get-CoverJpegBytes([string] $label, [int] $hue) {
	$bitmap = New-CoverBitmap $label $hue 300 300 $false
	$stream = New-Object IO.MemoryStream
	$bitmap.Save($stream, [Drawing.Imaging.ImageFormat]::Jpeg)
	$bitmap.Dispose()
	return ,$stream.ToArray()
}

$rate = 8000
$tones = @{}
function Get-Tone([double] $seconds, [int] $sampleRate) {
	$key = "$seconds@$sampleRate"
	if (-not $script:tones.ContainsKey($key)) { $script:tones[$key] = New-ToneBytes $sampleRate $seconds 330 }
	return ,$script:tones[$key]
}

function Get-SafeName([string] $name) {
	foreach ($c in [IO.Path]::GetInvalidFileNameChars()) { $name = $name.Replace([string]$c, '_') }
	return $name
}

# An album: Folder (relative), Album, AlbumArtist, Year, Genre, Cover (@{W;H;Png} or $null), CoverIn ('folder' or
# 'embedded'), Label, Hue, Seconds, Tracks (each a hashtable of tags, plus Folder, File, Seconds, Channels, Rate).
function Write-Album([hashtable] $album) {
	$folder = Join-Path $OutDir $album.Folder
	New-Item -ItemType Directory -Force $folder | Out-Null
	$embedded = $null
	if ($album.Cover -and $album.CoverIn -eq 'embedded') { $embedded = Get-CoverJpegBytes $album.Label $album.Hue }
	$coverFolders = @{}
	$number = 0
	foreach ($track in $album.Tracks) {
		$number++
		$trackFolder = if ($track.Folder) { Join-Path $folder $track.Folder } else { $folder }
		New-Item -ItemType Directory -Force $trackFolder | Out-Null
		if ($album.Cover -and $album.CoverIn -ne 'embedded' -and $album.CoverIn -ne 'top') { $coverFolders[$trackFolder] = $true }
		$tags = @{}
		foreach ($key in 'Album', 'AlbumArtist', 'Year', 'Genre') { if ($album.ContainsKey($key)) { $tags[$key] = $album[$key] } }
		foreach ($key in $track.Keys) { if ($key -notin 'Folder', 'File', 'Seconds', 'Channels', 'Rate') { $tags[$key] = $track[$key] } }
		if (-not $tags.ContainsKey('Track') -and -not $album.NoTrackNumbers) { $tags.Track = "$number" }
		$seconds = if ($track.Seconds) { $track.Seconds } elseif ($album.Seconds) { $album.Seconds } else { 4 }
		$channels = if ($track.Channels) { $track.Channels } else { 1 }
		$trackRate = if ($track.Rate) { $track.Rate } else { $script:rate }
		$file = if ($track.File) { $track.File } else { '{0:D2} - {1}.wav' -f $number, (Get-SafeName $track.Title) }
		Write-Track (Join-Path $trackFolder $file) $tags (Get-Tone $seconds $trackRate) $trackRate $channels $embedded
	}
	if ($album.Cover -and $album.CoverIn -eq 'top') { $coverFolders[$folder] = $true }
	foreach ($coverFolder in $coverFolders.Keys) {
		Save-Cover (Join-Path $coverFolder $(if ($album.Cover.Png) { 'cover.png' } else { 'cover.jpg' })) $album.Cover $album.Label $album.Hue
	}
}

function New-Tracks([string] $artist, [string[]] $titles) {
	return @($titles | ForEach-Object { @{ Artist = $artist; Title = $_ } })
}

$square = @{ W = 400; H = 400 }
$albums = @(
	# Discs in subfolders, a cover in each disc folder, disc subtitles.
	@{ Folder = '01 Multi-disc in subfolders\Aurora Collective - Northern Box (2015)'; Album = 'Northern Box'; AlbumArtist = 'Aurora Collective'; Year = '2015'; Genre = 'Ambient'
	   Cover = $square; Label = 'NB'; Hue = 200; Tracks = @(
		@{ Folder = 'Disc 1'; Disc = '1/3'; Track = '1'; Artist = 'Aurora Collective'; Title = 'Polar Night'; User = @{ DISCSUBTITLE = 'Winter' } },
		@{ Folder = 'Disc 1'; Disc = '1/3'; Track = '2'; Artist = 'Aurora Collective'; Title = 'Ice Field'; User = @{ DISCSUBTITLE = 'Winter' } },
		@{ Folder = 'Disc 1'; Disc = '1/3'; Track = '3'; Artist = 'Aurora Collective'; Title = 'Blue Hour'; User = @{ DISCSUBTITLE = 'Winter' } },
		@{ Folder = 'Disc 2'; Disc = '2/3'; Track = '1'; Artist = 'Aurora Collective'; Title = 'Thaw'; User = @{ DISCSUBTITLE = 'Spring' } },
		@{ Folder = 'Disc 2'; Disc = '2/3'; Track = '2'; Artist = 'Aurora Collective'; Title = 'Meltwater'; User = @{ DISCSUBTITLE = 'Spring' } },
		@{ Folder = 'Disc 3'; Disc = '3/3'; Track = '1'; Artist = 'Aurora Collective'; Title = 'Midnight Sun'; User = @{ DISCSUBTITLE = 'Summer' } },
		@{ Folder = 'Disc 3'; Disc = '3/3'; Track = '2'; Artist = 'Aurora Collective'; Title = 'White Nights'; User = @{ DISCSUBTITLE = 'Summer' } },
		@{ Folder = 'Disc 3'; Disc = '3/3'; Track = '3'; Artist = 'Aurora Collective'; Title = 'Long Day'; User = @{ DISCSUBTITLE = 'Summer' } }) },
	# Discs in subfolders with the only cover in the album folder above them: foobar2000 does not look there by default.
	@{ Folder = '01 Multi-disc in subfolders\River Static - Two Banks (2009)'; Album = 'Two Banks'; AlbumArtist = 'River Static'; Year = '2009'; Genre = 'Rock'
	   Cover = $square; CoverIn = 'top'; Label = 'TB'; Hue = 30; Tracks = @(
		@{ Folder = 'CD1'; Disc = '1'; Track = '1'; Artist = 'River Static'; Title = 'East Side' },
		@{ Folder = 'CD1'; Disc = '1'; Track = '2'; Artist = 'River Static'; Title = 'Ferry' },
		@{ Folder = 'CD2'; Disc = '2'; Track = '1'; Artist = 'River Static'; Title = 'West Side' },
		@{ Folder = 'CD2'; Disc = '2'; Track = '2'; Artist = 'River Static'; Title = 'Bridge' }) },
	# Two discs in one folder, file names 1-01, 2-01.
	@{ Folder = '02 Multi-disc in one folder\Velvet Engines - Double Feature (2018)'; Album = 'Double Feature'; AlbumArtist = 'Velvet Engines'; Year = '2018-10-05'; Genre = 'Synthpop'
	   Cover = $square; Label = 'DF'; Hue = 300; Tracks = @(
		@{ File = '1-01 Opening Credits.wav'; Disc = '1/2'; Track = '1'; Artist = 'Velvet Engines'; Title = 'Opening Credits' },
		@{ File = '1-02 Chase Scene.wav'; Disc = '1/2'; Track = '2'; Artist = 'Velvet Engines'; Title = 'Chase Scene' },
		@{ File = '1-03 Intermission.wav'; Disc = '1/2'; Track = '3'; Artist = 'Velvet Engines'; Title = 'Intermission'; Seconds = 1 },
		@{ File = '2-01 Second Reel.wav'; Disc = '2/2'; Track = '1'; Artist = 'Velvet Engines'; Title = 'Second Reel' },
		@{ File = '2-02 Plot Twist.wav'; Disc = '2/2'; Track = '2'; Artist = 'Velvet Engines'; Title = 'Plot Twist' },
		@{ File = '2-03 End Credits.wav'; Disc = '2/2'; Track = '3'; Artist = 'Velvet Engines'; Title = 'End Credits'; Seconds = 12 }) },
	# One disc tagged Disc 1/1: the label "Disc 1" is the same for the whole album (Hide uniform labels).
	@{ Folder = '02 Multi-disc in one folder\Velvet Engines - Single Disc (2019)'; Album = 'Single Disc'; AlbumArtist = 'Velvet Engines'; Year = '2019'; Genre = 'Synthpop'
	   Cover = $square; Label = 'SD'; Hue = 320; Tracks = @(
		@{ Disc = '1/1'; Artist = 'Velvet Engines'; Title = 'Only Side A' },
		@{ Disc = '1/1'; Artist = 'Velvet Engines'; Title = 'Only Side B' },
		@{ Disc = '1/1'; Artist = 'Velvet Engines'; Title = 'Only Side C' }) },
	# Compilation: album artist Various Artists, a different artist on every track.
	@{ Folder = '03 Compilations\Various Artists - Summer Hits 2024'; Album = 'Summer Hits 2024'; AlbumArtist = 'Various Artists'; Year = '2024'; Genre = 'Pop'
	   Cover = $square; Label = 'SH'; Hue = 50; Tracks = @(
		@{ Artist = 'Sunny Day'; Title = 'Beach Party' },
		@{ Artist = 'The Waves'; Title = 'Surf''s Up' },
		@{ Artist = 'DJ Coast feat. Mira'; Title = 'Heatwave' },
		@{ Artist = 'Lime & Soda'; Title = 'Fizz' },
		@{ Artist = 'Sunny Day'; Title = 'Sunset Drive' },
		@{ Artist = 'Marco Polo Trio'; Title = 'Isla' }) },
	# A split release: two artists, four tracks each, one album artist.
	@{ Folder = '03 Compilations\Split - Night Bus Vol.3'; Album = 'Night Bus Vol.3'; AlbumArtist = 'Various Artists'; Year = '2021'; Genre = 'Electronic'
	   Cover = $square; Label = 'NB3'; Hue = 260; Tracks = (New-Tracks 'Owl Line' 'Stop 1', 'Stop 2', 'Stop 3', 'Stop 4') + (New-Tracks 'Late Tram' 'Depot', 'Terminus', 'Last Call', 'Walk Home') },
	# The same album title by two artists.
	@{ Folder = '04 Same title, different artists\Iron Lark - Greatest Hits'; Album = 'Greatest Hits'; AlbumArtist = 'Iron Lark'; Year = '2010'; Genre = 'Metal'
	   Cover = $square; Label = 'IL'; Hue = 0; Tracks = New-Tracks 'Iron Lark' 'Anvil', 'Forge', 'Spark' },
	@{ Folder = '04 Same title, different artists\Paper Swans - Greatest Hits'; Album = 'Greatest Hits'; AlbumArtist = 'Paper Swans'; Year = '2012'; Genre = 'Folk'
	   Cover = $square; Label = 'PS'; Hue = 140; Tracks = New-Tracks 'Paper Swans' 'Fold', 'Crease', 'Origami' },
	# Covers of every shape and kind.
	@{ Folder = '05 Cover shapes\Wide Cover (16x9)'; Album = 'Wide Cover'; AlbumArtist = 'Shape Tester'; Year = '2020'; Cover = @{ W = 640; H = 360 }; Label = 'W'; Hue = 10; Tracks = New-Tracks 'Shape Tester' 'Landscape 1', 'Landscape 2', 'Landscape 3' },
	@{ Folder = '05 Cover shapes\Tall Cover (2x3)'; Album = 'Tall Cover'; AlbumArtist = 'Shape Tester'; Year = '2020'; Cover = @{ W = 300; H = 450 }; Label = 'T'; Hue = 100; Tracks = New-Tracks 'Shape Tester' 'Portrait 1', 'Portrait 2', 'Portrait 3', 'Portrait 4', 'Portrait 5', 'Portrait 6', 'Portrait 7', 'Portrait 8' },
	@{ Folder = '05 Cover shapes\Tiny Cover (40px)'; Album = 'Tiny Cover'; AlbumArtist = 'Shape Tester'; Year = '2020'; Cover = @{ W = 40; H = 40 }; Label = 't'; Hue = 160; Tracks = New-Tracks 'Shape Tester' 'Small 1', 'Small 2' },
	@{ Folder = '05 Cover shapes\Huge Cover (2400px)'; Album = 'Huge Cover'; AlbumArtist = 'Shape Tester'; Year = '2020'; Cover = @{ W = 2400; H = 2400 }; Label = 'HUGE'; Hue = 220; Tracks = New-Tracks 'Shape Tester' 'Big 1', 'Big 2' },
	@{ Folder = '05 Cover shapes\Transparent PNG Cover'; Album = 'Transparent Cover'; AlbumArtist = 'Shape Tester'; Year = '2020'; Cover = @{ W = 400; H = 400; Png = $true }; Label = 'PNG'; Hue = 280; Tracks = New-Tracks 'Shape Tester' 'See Through 1', 'See Through 2' },
	@{ Folder = '05 Cover shapes\Embedded Cover Only'; Album = 'Embedded Cover'; AlbumArtist = 'Shape Tester'; Year = '2020'; Cover = $square; CoverIn = 'embedded'; Label = 'EMB'; Hue = 330; Tracks = New-Tracks 'Shape Tester' 'Inside 1', 'Inside 2', 'Inside 3' },
	@{ Folder = '05 Cover shapes\No Cover At All'; Album = 'No Cover'; AlbumArtist = 'Shape Tester'; Year = '2020'; Tracks = New-Tracks 'Shape Tester' 'Bare 1', 'Bare 2', 'Bare 3' },
	@{ Folder = '05 Cover shapes\No Cover, One Track'; Album = 'No Cover Single'; AlbumArtist = 'Shape Tester'; Year = '2021'; Tracks = New-Tracks 'Shape Tester' 'Lonely' },
	# Names: long, non-Latin, emoji, brackets, angle brackets (foobar2000's dim and highlight marks in the Default UI).
	@{ Folder = '06 Names\Very Long Names'; Album = 'An Extraordinarily Long Album Title That Keeps Going Well Past the Width of Any Reasonable Column (Deluxe Anniversary Edition)'; AlbumArtist = 'The Band With a Name Longer Than Most Song Titles and Then Some'; Year = '2016'
	   Cover = $square; Label = 'LN'; Hue = 70; Tracks = @(
		@{ Artist = 'The Band With a Name Longer Than Most Song Titles and Then Some'; Title = 'A Song Whose Title Alone Could Fill a Whole Row in the Playlist If You Let It Run On and On' },
		@{ Artist = 'The Band With a Name Longer Than Most Song Titles and Then Some'; Title = 'Short' }) },
	@{ Folder = '06 Names\Korean Album'; Album = '밤하늘의 노래'; AlbumArtist = '달빛 악단'; Year = '2022'; Genre = '발라드'; Cover = $square; Label = '달'; Hue = 240; Tracks = New-Tracks '달빛 악단' '첫 번째 별', '은하수를 건너', '새벽 세 시', '안녕, 여름' },
	@{ Folder = '06 Names\Japanese Album'; Album = '夏の終わりに'; AlbumArtist = '青い鳥バンド'; Year = '2017'; Genre = 'J-Pop'; Cover = $square; Label = '夏'; Hue = 180; Tracks = New-Tracks '青い鳥バンド' '花火', '帰り道', 'さよなら' },
	@{ Folder = '06 Names\Emoji Album'; Album = 'Feelings 🎧'; AlbumArtist = 'Pixel Heart 💜'; Year = '2023'; Cover = $square; Label = ':)'; Hue = 290; Tracks = New-Tracks 'Pixel Heart 💜' 'Happy 😀', 'Rainy Day 🌧️', 'Coffee ☕ Break', 'Night 🌙 Drive 🚗' },
	@{ Folder = '06 Names\Brackets Everywhere'; Album = 'Bracket Test (Remastered) [2011]'; AlbumArtist = 'Paren Thesis'; Year = '1994'; Cover = $square; Label = '()'; Hue = 120; Tracks = @(
		@{ Artist = 'Paren Thesis'; Title = 'Song (Live)' },
		@{ Artist = 'Paren Thesis'; Title = 'Song [Remastered 2011]' },
		@{ Artist = 'Paren Thesis'; Title = 'Song {Demo}' },
		@{ Artist = 'Paren Thesis'; Title = 'Song (Live) [Bonus Track] (Mono)' },
		@{ Artist = 'Paren Thesis'; Title = 'No Brackets Here' },
		@{ Artist = 'Paren Thesis'; Title = '(Starts With Bracket) End' }) },
	@{ Folder = '06 Names\Angle Brackets'; Album = 'Angle <Dim> Test'; AlbumArtist = 'Less Greater'; Year = '2025'; Cover = $square; Label = '<>'; Hue = 20; Tracks = @(
		@{ Artist = 'Less Greater'; Title = 'Plain <dimmed part>' },
		@{ Artist = 'Less Greater'; Title = 'Plain >highlighted part<' },
		@{ Artist = 'Less Greater'; Title = 'I <3 Music' },
		@{ Artist = 'Less Greater'; Title = 'A > B and C < D' }) },
	# Missing tags.
	@{ Folder = '07 Missing tags\Loose singles (no album)'; Cover = $null; Tracks = @(
		@{ Artist = 'Lone Wolf'; Title = 'Single One'; Year = '2020' },
		@{ Artist = 'Stray Cat'; Title = 'Single Two' },
		@{ Artist = 'Lone Wolf'; Title = 'Single Three'; Year = '2022' }) },
	@{ Folder = '07 Missing tags\No artist'; Album = 'Mystery Tape'; Year = '1999'; Cover = $square; Label = '?'; Hue = 200; Tracks = @(
		@{ Title = 'Unknown A' }, @{ Title = 'Unknown B' }, @{ Title = 'Unknown C' }) },
	@{ Folder = '07 Missing tags\No track numbers'; Album = 'Unnumbered'; AlbumArtist = 'Count Zero'; Cover = $square; Label = '#'; Hue = 40; NoTrackNumbers = $true; Tracks = New-Tracks 'Count Zero' 'Zebra', 'Apple', 'Mango' },
	@{ Folder = '07 Missing tags\Only file names'; Cover = $null; NoTrackNumbers = $true; Tracks = @(
		@{ File = 'untitled recording 1.wav' }, @{ File = 'untitled recording 2.wav' }) },
	# Order and dates.
	@{ Folder = '08 Order and dates\Shuffled Files'; Album = 'Out of Order'; AlbumArtist = 'Disorder'; Year = '2014'; Cover = $square; Label = 'OO'; Hue = 90; Tracks = @(
		@{ File = 'a.wav'; Track = '3'; Artist = 'Disorder'; Title = 'Third' },
		@{ File = 'b.wav'; Track = '1'; Artist = 'Disorder'; Title = 'First' },
		@{ File = 'c.wav'; Track = '4'; Artist = 'Disorder'; Title = 'Fourth' },
		@{ File = 'd.wav'; Track = '2'; Artist = 'Disorder'; Title = 'Second' }) },
	@{ Folder = '08 Order and dates\Reissue With Original Date'; Album = 'Old Gold'; AlbumArtist = 'Vintage Sound'; Year = '2021-03-12'; Cover = $square; Label = 'OG'; Hue = 45; Tracks = @(
		@{ Artist = 'Vintage Sound'; Title = 'Classic'; User = @{ ORIGINALDATE = '1974-06-01'; RELEASEDATE = '2021-03-12'; PUBLISHER = 'Reissue Records'; CATALOGNUMBER = 'RR-001' } },
		@{ Artist = 'Vintage Sound'; Title = 'Evergreen'; User = @{ ORIGINALDATE = '1974-06-01'; RELEASEDATE = '2021-03-12'; PUBLISHER = 'Reissue Records'; CATALOGNUMBER = 'RR-001' } }) },
	@{ Folder = '08 Order and dates\One Album in Two Folders\Part A'; Album = 'Scattered'; AlbumArtist = 'Two Rooms'; Year = '2013'; Cover = $square; Label = 'S1'; Hue = 150; Tracks = @(
		@{ Track = '1'; Artist = 'Two Rooms'; Title = 'Room One' }, @{ Track = '2'; Artist = 'Two Rooms'; Title = 'Room Two' }) },
	@{ Folder = '08 Order and dates\One Album in Two Folders\Part B'; Album = 'Scattered'; AlbumArtist = 'Two Rooms'; Year = '2013'; Cover = $square; Label = 'S2'; Hue = 170; Tracks = @(
		@{ Track = '3'; Artist = 'Two Rooms'; Title = 'Room Three' }, @{ Track = '4'; Artist = 'Two Rooms'; Title = 'Room Four' }) },
	# Sizes and lengths.
	@{ Folder = '09 Sizes and lengths\Single Track Album'; Album = 'Just One'; AlbumArtist = 'Solo Act'; Year = '2018'; Cover = $square; Label = '1'; Hue = 60; Tracks = New-Tracks 'Solo Act' 'The Only Song' },
	@{ Folder = '09 Sizes and lengths\Forty Track Album'; Album = 'Endless Sessions'; AlbumArtist = 'Studio Marathon'; Year = '2011'; Cover = $square; Label = '40'; Hue = 110; Seconds = 0.5; Tracks = New-Tracks 'Studio Marathon' (1..40 | ForEach-Object { "Take $_" }) },
	@{ Folder = '09 Sizes and lengths\Long and Short Tracks'; Album = 'Extremes'; AlbumArtist = 'Range Finder'; Year = '2019'; Cover = $square; Label = '<->'; Hue = 350; Tracks = @(
		@{ Artist = 'Range Finder'; Title = 'Blink'; Seconds = 0.3 },
		@{ Artist = 'Range Finder'; Title = 'Long Haul (one minute)'; Seconds = 60 },
		@{ Artist = 'Range Finder'; Title = 'Stereo Track'; Channels = 2 }) },
	# One artist, several albums in artist/year folders: the artist presets group them under one header.
	@{ Folder = '10 Artist discography\Copper Hollow\2005 - First Light'; Album = 'First Light'; AlbumArtist = 'Copper Hollow'; Year = '2005'; Genre = 'Indie'; Cover = $square; Label = 'FL'; Hue = 25; Tracks = New-Tracks 'Copper Hollow' 'Dawn', 'Embers', 'Kindling' },
	@{ Folder = '10 Artist discography\Copper Hollow\2008 - Second Wind'; Album = 'Second Wind'; AlbumArtist = 'Copper Hollow'; Year = '2008'; Genre = 'Indie'; Cover = $square; Label = 'SW'; Hue = 75; Tracks = New-Tracks 'Copper Hollow' 'Gust', 'Sail', 'Kite', 'Drift' },
	@{ Folder = '10 Artist discography\Copper Hollow\2012 - Third Rail (Live)'; Album = 'Third Rail (Live)'; AlbumArtist = 'Copper Hollow'; Year = '2012'; Genre = 'Indie'; Cover = $square; Label = 'TR'; Hue = 125; Tracks = New-Tracks 'Copper Hollow' 'Intro (Live)', 'Gust (Live)', 'Dawn (Live)' },
	@{ Folder = '10 Artist discography\Copper Hollow\2014 - Rarities'; Album = 'Rarities'; AlbumArtist = 'Copper Hollow'; Year = '2014'; Genre = 'Indie'; Tracks = @(
		@{ Artist = 'Copper Hollow'; Title = 'B-Side'; Comment = 'Recorded in one take.' },
		@{ Artist = 'Copper Hollow feat. Iron Lark'; Title = 'Collab'; Composer = 'C. Hollow / I. Lark' }) },
	# One album whose last tracks have another sample rate: with the sample rate shown beside the cover, its cover splits.
	@{ Folder = '11 Mixed quality\Signal Mix - Two Rates (2001)'; Album = 'Two Rates'; AlbumArtist = 'Signal Mix'; Year = '2001'; Genre = 'Electronic'; Cover = $square; Label = 'TR'; Hue = 210; Tracks = @(
		@{ Artist = 'Signal Mix'; Title = 'Low One' },
		@{ Artist = 'Signal Mix'; Title = 'Low Two' },
		@{ Artist = 'Signal Mix'; Title = 'Low Three' },
		@{ Artist = 'Signal Mix'; Title = 'High One'; Rate = 16000 },
		@{ Artist = 'Signal Mix'; Title = 'High Two'; Rate = 16000 }) }
)

# Only a folder this script made (its README.txt says so) or an empty one is cleared, so a wrong -OutDir deletes nothing else.
if (Test-Path $OutDir) {
	$readme = Join-Path $OutDir 'README.txt'
	$ownFolder = (Test-Path $readme) -and ((Get-Content -Encoding utf8 -TotalCount 1 $readme) -like 'GroupPlaylist test library*')
	if (-not $ownFolder -and (Get-ChildItem -Force $OutDir | Select-Object -First 1)) {
		throw "$OutDir holds files this script did not make. Pick an empty folder or the one it made before."
	}
	Remove-Item $OutDir -Recurse -Force
}
New-Item -ItemType Directory -Force $OutDir | Out-Null
foreach ($album in $albums) { Write-Album $album }

@'
GroupPlaylist test library (tools\make-variety-library.ps1). Every track is a short tone in a WAV file with ID3 tags.

01 Multi-disc in subfolders   Disc 1/2/3 folders with a cover in each and disc subtitles (DISCSUBTITLE); CD1/CD2 with
                              the only cover in the album folder above (foobar2000 does not look there by default).
02 Multi-disc in one folder   1-01, 2-01 file names in one folder; an album tagged Disc 1/1 (for Hide uniform labels).
03 Compilations               Various Artists, a different artist per track; a split release of two artists.
04 Same title...              "Greatest Hits" by two artists.
05 Cover shapes               16:9, 2:3, 40 px, 2400 px, transparent PNG, embedded in the file only, none, none with one track.
06 Names                      Very long names, Korean, Japanese, emoji, brackets ( ) [ ] { }, angle brackets < >.
07 Missing tags               No album, no artist, no track numbers, no tags at all.
08 Order and dates            Track numbers out of file order, original and release dates, one album split in two folders.
09 Sizes and lengths          One track, forty tracks, a 0.3 s track, a one-minute track, a stereo track.
10 Artist discography         One artist, four albums in year folders, one without a cover, a comment and a composer.
11 Mixed quality              One album: three tracks at 8000 Hz, two at 16000 Hz.
'@ | Set-Content -Encoding utf8 (Join-Path $OutDir 'README.txt')

$count = (Get-ChildItem $OutDir -Recurse -Filter *.wav).Count
Write-Output "Wrote $($albums.Count) albums ($count tracks) to $OutDir"

# Showcase

Games and projects made with Conqueror's Engine. Every game is one small JSON file in this folder; the website
shows them on [conquerorsengine.com/games](https://conquerorsengine.com/games).

Your game stays where it is (itch.io, Steam, your own repository). Only a card for it lives here.

## Add your game with a pull request

1. Fork this repository.
2. Copy `_example.json` to `Showcase/<your-game>.json` and fill it in.
3. Put a screenshot next to it, named as in the `image` field (`.webp`, `.png` or `.jpg`, 16:9, at least 1280x720,
   under 500 KB).
4. Open a pull request. The pull request form (`showcase.md`) lists what we check.
5. We review it. When it is merged, the game appears on the website.

If you do not want to use a pull request, open the [Showcase submission form](https://github.com/conquerorsengine/conqueror/issues/new?template=showcase.yml)
instead and we add the file for you.

## The JSON file

```json
{
  "name": "My Game",
  "url": "https://example.itch.io/my-game",
  "description": "One or two plain sentences about the game.",
  "author": "Your name",
  "image": "my-game.webp"
}
```

| Field | Meaning |
|-------|---------|
| `name` | The game's name. |
| `url` | Where people can play or see it: itch.io, Steam, a web page or a repository. Must start with `https://`. |
| `description` | One or two sentences, at most 220 characters. |
| `author` | Your name or studio. |
| `image` | The screenshot's file name in this folder. |

## What we check

- The game is made with Conqueror's Engine.
- The link opens and leads to the game or its page.
- You made the screenshot or may use it.
- The description is plain and true.

Files whose names start with `_` (like `_example.json`) are not shown on the website.

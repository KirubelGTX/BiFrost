// StripComments.js
// Takes comments out of a text before the Server sends it to a visitor who is not logged in.
// Removes whole-line // comments, CSS block comments and HTML comments. Source files keep their comments.

// StripComments: returns the text without HTML comments, CSS block comments and whole-line // comments. Calls replace.
function StripComments(Text) {
  return Text
    .replace(/<!--[\s\S]*?-->/g, "")
    .replace(/\/\*[\s\S]*?\*\//g, "")
    .replace(/^[ \t]*\/\/.*(\r?\n|$)/gm, "");
}

module.exports = { StripComments };
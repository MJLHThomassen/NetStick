// The text editor is CodeMirror. This gives it our colors.
import { EditorState } from "@codemirror/state";
import { EditorView } from "@codemirror/view";
import { basicSetup } from "codemirror";

export type { EditorView };

const THEME = EditorView.theme({
  "&": { height: "100%", backgroundColor: "var(--surface)", color: "var(--text)", fontSize: "16px" },
  "&.cm-focused": { outline: "3px solid var(--accent)" },
  ".cm-scroller:focus-visible, .cm-textfield:focus-visible, .cm-button:focus-visible": { outline: "3px solid var(--accent)" },
  ".cm-scroller": { fontFamily: "var(--font-code)", lineHeight: "24px" },
  ".cm-content": { caretColor: "var(--text)" },
  ".cm-cursor": { borderLeftColor: "var(--text)" },
  ".cm-gutters": { backgroundColor: "var(--soft)", color: "var(--muted)", borderRight: "1px solid var(--border)" },
  ".cm-activeLine": { backgroundColor: "color-mix(in srgb, var(--accent) 8%, transparent)" },
  ".cm-activeLineGutter": { backgroundColor: "var(--accent-tint)", color: "var(--accent)" },
  "&.cm-focused > .cm-scroller > .cm-selectionLayer .cm-selectionBackground, .cm-selectionBackground": { backgroundColor: "color-mix(in srgb, var(--accent) 35%, transparent)" },
  ".cm-selectionMatch": { backgroundColor: "color-mix(in srgb, var(--accent) 20%, transparent)" },
  // The search box, Ctrl+F opens it.
  ".cm-panels": { backgroundColor: "var(--soft)", color: "var(--text)", fontFamily: "var(--font-text)" },
  ".cm-textfield, .cm-button": { border: "1px solid var(--control)", borderRadius: "0", backgroundColor: "var(--surface)", backgroundImage: "none", color: "var(--text)", fontSize: "14px" },
});

/**
 * Put a text editor on the page.
 * @param onChange Is called after each change. It gets true if the text is different from the start.
 */
export function createEditor(parent: HTMLElement, text: string, label: string, onChange: (isChanged: boolean) => void): EditorView {
  // The server blocks style elements for safety. In a shadow root the editor doesn't need them.
  const root = parent.attachShadow({ mode: "open" });
  const start = EditorState.create({
    doc: text,
    extensions: [
      basicSetup,
      THEME,
      EditorView.lineWrapping,
      EditorView.contentAttributes.of({ "aria-label": label }),
      EditorView.updateListener.of((update) => {
        if (update.docChanged) onChange(!update.state.doc.eq(start.doc));
      }),
    ],
  });
  const view = new EditorView({ state: start, root, parent: root });
  view.focus();
  return view;
}

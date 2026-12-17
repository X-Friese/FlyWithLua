# FlyWithLua documentation

Starting with FlyWithLua v2.8.26+, the canonical source for the FlyWithLua NG+ Reference Manual is now Markdown:

- `FlyWithLua/Documentation/md/FlyWithLua_Manual_en.md` (viewable directly on GitHub and live inside X-Plane via `Plugins -> FlyWithLua -> Reference Manual`)
- `FlyWithLua/Documentation/FlyWithLua_Manual_en.pdf` (generated from Markdown; also mirrored to `docs/FlyWithLua_Manual_en.pdf`)

The original LaTeX sources (`FlyWithLua_Manual_en.tex`, `Creating_a_digital_instrument.tex`, `HeliTrim_Manual_en.tex`) and images in this directory are kept for historical reference.

## Building Legacy LaTeX PDFs

    # Install prerequisites (Ubuntu):
    $ sudo apt-get install texlive-latex-extra texlive-fonts-recommended texlive-latex-recommended make

    $ make && make clean # Build PDF files and then remove intermittent garbage LaTeX tends to produce.



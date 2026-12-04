# ste-lint

`ste-lint.py` checks the structure of English text against rules of Simplified Technical
English (ASD-STE100): no semicolon, short sentences, no phrasal verb, one word for one thing.
It does not use the ASD dictionary, and it does not make a text STE compliant.

The script is a copy from <https://github.com/danyuchn/asd-ste100-skill> (MIT licence, see
`LICENSE`). Do not change it here: take a newer copy from that project.

```sh
python tools/ste-lint/ste-lint.py README.md            # each finding, with its line
python tools/ste-lint/ste-lint.py --baseline 55 *.md   # exit code 1 above 55 hard findings
```

CI runs it on the documents of the repository root, as a job that does not block
(`CI-CD.md` § The jobs). When the number of hard findings goes down, lower `--baseline` in
`.github/workflows/ci.yml`.

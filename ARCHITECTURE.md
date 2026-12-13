# Desktop architecture

Desktop links only Kernel's C ABI and Motion's public QML module. The Study QObject adapter owns workspace lifetime and transfers values between Qt and Kernel. QML presents state and submits user input through this adapter. SQLite access and scoring stay in Kernel.

| Owner | Capabilities |
| --- | --- |
| Kernel | Questions, import/export, classification, profiles, allocation, marking, session state, persistence, reviews, concepts and analytics |
| Motion | Reusable QML controls, theme tokens, animation primitives, rendering assets and gallery |
| Desktop | Windows, routes, onboarding, file selection, adapter, workspace lifecycle, dependency composition and cross-repository tests |

Neither library depends on the other. Fancy.ai is an optional read-only test oracle.

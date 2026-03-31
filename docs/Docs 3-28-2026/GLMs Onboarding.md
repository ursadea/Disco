\# Project Onboarding Summary: Disco Flight Assistant



\## Overview

\*\*Disco\*\* is an AI-powered flight assistant that provides immersive, natural voice interaction with DCS World aircraft through the DCS-BIOS interface. The system acts as a virtual crew member (RIO/WSO) for multi-seat aircraft or as an intelligent cockpit assistant.



\---



\## Key Learnings



\### 1. \*\*Eight Core Operating Modes\*\*



| Mode | Description | Example Commands |

|------|-------------|------------------|

| \*\*Mode 1: Direct Pilot Control\*\* | Voice commands mapped to individual cockpit controls | "Master Arm On", "Gear down", "Flaps half" |

| \*\*Mode 2: Pilot Semi-Automation\*\* | Multi-step automation via intent phrases | "Rig for landing", "Cold start", "Fence in" |

| \*\*Mode 3: Information Mode\*\* (Experimental) | Query aircraft state/mission context | "What's our heading?", "Fuel state?" |

| \*\*Mode 4: Educational Mode\*\* | Step-by-step instructional guidance | "How do I fire a Maverick?", "Walk me through carrier landing" |

| \*\*Mode 5: Direct WSO/RIO Control\*\* | Voice manipulation of backseat systems | "Set flare program one", "Tune TACAN 71X" |

| \*\*Mode 6: WSO/RIO Task Automation\*\* | Multi-step autonomous task execution | "Lock that bandit", "Engage target with Sparrow" |

| \*\*Mode 7: Interactive Checklists\*\* | Structured read-and-acknowledge system | "Give me the landing checklist" |

| \*\*Mode 8: Banter Mode\*\* (Overlay) | Context-aware immersion layer | "That was a close one", "We're painting him good" |



\---



\### 2. \*\*Aircraft-Specific Functional Scope\*\*



\#### F-4E Phantom II

\- \*\*Weapons\*\*: AIM-7 Sparrow, AIM-9 Sidewinder, AGM-65 Maverick, Mk-series bombs, CBU, Gun

\- \*\*Direct Commands\*\*: "Arm Sparrow", "Select Sidewinders", "Set ripple quantity 4"

\- \*\*Semi-Automation\*\*: "Configure for bombing" → Master Arm ON + Select bombs + Set ripple + Set interval + Set sight mode + Radar A/G mode



\#### F-14 Tomcat

\- \*\*Weapons\*\*: AIM-54 Phoenix, AIM-7 Sparrow, AIM-9 Sidewinder, Mk-series bombs, LANTIRN, Gun

\- \*\*Direct Commands\*\*: "Select Phoenix", "Arm Phoenix", "Set radar TWS", "Pulse Doppler search"

\- \*\*Semi-Automation\*\*: 

&#x20; - "Set up for long-range intercept" → Radar TWS + 100-mile range + Phoenix selected + IFF interrogation

&#x20; - "Configure for carrier landing" → DLC armed + Hook down + Flaps full + Master Arm SAFE + Radar standby



\---



\### 3. \*\*AI Behavioral Principles\*\*

1\. \*\*Immersion First\*\* - Prioritize believable interaction over mechanical execution

2\. \*\*Varied Responses\*\* - No robotic repetition; diverse phrasing

3\. \*\*Honest Capability Boundaries\*\* - Admit when information isn't available via DCS-BIOS

4\. \*\*Modular Per Aircraft\*\* - Each aircraft has its own module

5\. \*\*Fail Gracefully\*\* - Request clarification on ambiguous commands



\---



\### 4. \*\*Architecture Requirements\*\*



Each aircraft module must define:

\- Voice grammar set (natural language flexibility)

\- Control mappings (to DCS-BIOS addresses)

\- Automation routines (multi-step procedures)

\- Checklist library

\- Weapon profiles

\- Banter pool (context-aware responses)



\---



\### 5. \*\*TTS/ASR Design Goals\*\*

\- Low latency response

\- Clear military-style voice with emotion modulation (calm, tense, urgent)

\- Natural prosody and configurable voice profiles

\- Confidence-based handling: request repeat on low confidence, clarify on ambiguity



\---



\## End-State Vision

The system should feel like a \*\*competent RIO/WSO\*\*, a \*\*responsive crew chief\*\*, or a \*\*knowledgeable instructor\*\* - essentially creating the illusion of a human presence in the cockpit that the user forgets is software.


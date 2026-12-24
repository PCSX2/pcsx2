// SPDX-FileCopyrightText: 2002-2026 PCSX2 Dev Team
// SPDX-License-Identifier: GPL-3.0+

#pragma once

#include "IPU.h"

struct IPUDMAStatus {
	bool InProgress;
	bool DMAFinished;
};

struct IPUStatus {
	bool DataRequested;
	bool WaitingOnIPUFrom;
	bool WaitingOnIPUTo;
	bool OutProcessing;         // The current macroblock's output is being produced.
	bool OutHasMacroBlock;      // A macroblock has already been output by this command.
	bool Draining;              // Decoding is done, waiting for the IPU output FIFO to empty before IPU_CTRL.BUSY clears.
	bool OutChunkLate;          // PACK: the current 8 QW couldn't all go into the IPU output FIFO when due.
	bool TableTailCycles;       // SETIQ/SETVQ: table read, IPU_CTRL.BUSY stays on until NextOutputCycle.
	u64 NextOutputCycle;        // Earliest cycle the next macroblock's output may start.
	u64 OutProcessingStartCycle;// Cycle the current macroblock's output started.
	u32 OutMBCycles;            // Cycles the core takes to produce one macroblock of output (0 = unpaced).
	u32 OutMBQW;                // Size of the current macroblock's output in QW.
	u32 OutIdleCycles;          // Gap between one macroblock's output ending and the next one starting.
	u64 FromIPUDrainEnd;        // Cycle the IPU0 DMA finishes its current burst.
};

extern void ipuCMDProcess();
extern void ipu0Interrupt();
extern void ipu1Interrupt();

extern void dmaIPU0();
extern void dmaIPU1();
extern void IPU0dma();
extern void IPU1dma();

extern void ipuDmaReset();
extern IPUDMAStatus IPU1Status;
extern IPUStatus IPUCoreStatus;

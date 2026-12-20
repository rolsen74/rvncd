
/*
** SPDX-License-Identifier: GPL-3.0-or-later
** Copyright (c) 2023-2026 Rene W. Olsen < renewolsen @ gmail . com >
*/

// --

#include "rVNCd.h"

// --

static void
myProcess_Main ( struct Config * cfg UNUSED )
{
	U32 mask;
	U32 wait;

	SHELLBUF_LOCK ();
	ShellBuf_Enable = TRUE;
	SHELLBUF_UNLOCK ();

	wait = NET_EXIT_SIGNAL;

	while ( TRUE )
	{
		mask = CheckSignal ( wait );

		if ( ( mask & ( NET_EXIT_SIGNAL ) ) == ( NET_EXIT_SIGNAL ) )
		{
			break;
		}

		SHELLBUF_FLUSH ();
		Delay ( 15 );
	}

	SHELLBUF_LOCK ();
	SHELLBUF_FLUSH ();
	ShellBuf_Enable = FALSE;
	SHELLBUF_UNLOCK ();
}

// --

static S32
myProcess_Init ( struct Config * cfg UNUSED )
{
	S32 retval;

	retval = FALSE;

	retval = TRUE;

	// bailout:

	return ( retval );
}

// --

static void
myProcess_Free ( struct Config * cfg UNUSED )
{
}

// --

static void
myServerProcess ( void )
{
	struct StartMessage * sm;
	struct Config *		  Config;
	struct Task *		  Parent;
	struct Task *		  Self;
	S32					  stat;

	//--------

	Self = FindTask ( NULL );

	while ( TRUE )
	{
		sm = Self->tc_UserData;

		if ( sm )
		{
			break;
		}

		Delay ( 2 );
	}

	Parent = NULL;
	Config = sm->Config;

	//--------

	Config->ShellBuf_Exit	   = NULL;
	Config->cfg_ShellBufStatus = PROCESS_Starting;

	stat = myProcess_Init ( Config );

	if ( stat )
	{
		Config->ShellBuf_Task	   = Self;
		Config->cfg_ShellBufStatus = PROCESS_Running;

		// Set signal after Status
		Process_ReplyStart ( sm, TRUE );

		// --

		SetTaskPri ( Self, PRI_SHELL );
		myProcess_Main ( Config );
		SetTaskPri ( Self, PRI_SHUTDOWN );

		// --

		Parent = Process_BeginCleanup ( &Config->cfg_ShellBufStatus, &Config->ShellBuf_Task, &Config->ShellBuf_Exit );
	}

	myProcess_Free ( Config );

	Config->cfg_ShellBufStatus = PROCESS_Stopped;

	//--------

	if ( ! stat )
	{
		Process_ReplyStart ( sm, FALSE );
	}
	else if ( Parent )
	{
		Forbid ();
		Signal ( Parent, SIGBREAKF_CTRL_F );
	}
}

// --

S32
myStart_ShellBuf ( struct Config * cfg )
{
	struct StartMessage msg;
	struct Process *	process;
	S32					error;
	S32					signal;

	error = TRUE;

	if ( DoVerbose > 2 )
	{
		printf ( "myStart_ShellBuf\n" );
	}

	// 0 = off, 1 = starting, 2 = running, 3 = shutting down

	while ( ( cfg->cfg_ShellBufStatus == PROCESS_Starting ) || ( cfg->cfg_ShellBufStatus == PROCESS_Stopping ) )
	{
		Delay ( 2 );
	}

	if ( cfg->cfg_ShellBufStatus == PROCESS_Stopped )
	{
		signal = AllocSignal ( -1 );
		if ( signal < 0 )
		{
			return ( TRUE );
		}
		msg.Parent = FindTask ( NULL );
		msg.Signal = 1UL << signal;
		msg.Config = cfg;

#ifdef _AOS4_

		process = CreateNewProcTags ( NP_Name, "rVNCd : ShellBuf Process", NP_Priority, PRI_STARTUP, NP_Entry, myServerProcess,
									  NP_Child, TRUE, NP_UserData, &msg, TAG_END );

#else

		process = CreateNewProcTags ( NP_Name, "rVNCd : ShellBuf Process", NP_Priority, PRI_STARTUP, NP_Entry, myServerProcess,
									  TAG_END );

#endif

		if ( process )
		{
#ifndef _AOS4_
			process->pr_Task.tc_UserData = &msg;
#endif

			Wait ( msg.Signal );
			error = ! msg.Started;
		}
		FreeSignal ( signal );
	}
	else if ( cfg->cfg_ShellBufStatus == PROCESS_Running )
	{
		error = FALSE;
	}

	return ( error );
}

// --

void
myStop_ShellBuf ( struct Config * cfg )
{
	Process_Stop ( &cfg->cfg_ShellBufStatus, &cfg->ShellBuf_Task, &cfg->ShellBuf_Exit, NULL, "ShellBuf" );
}

// --

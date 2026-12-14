// SPDX-License-Identifier: BSD-2-Clause
/*
 * Copyright (c) 2021 MediaTek Inc.
 */

/*! \file   "cnm_timer.c"
 *    \brief
 *
 */


/*******************************************************************************
 *                         C O M P I L E R   F L A G S
 *******************************************************************************
 */

/*******************************************************************************
 *                    E X T E R N A L   R E F E R E N C E S
 *******************************************************************************
 */
#include "precomp.h"

/*******************************************************************************
 *                              C O N S T A N T S
 *******************************************************************************
 */
#define DUMP_TIMER			TRUE

/*******************************************************************************
 *                             D A T A   T Y P E S
 *******************************************************************************
 */

/*******************************************************************************
 *                            P U B L I C   D A T A
 *******************************************************************************
 */

/*******************************************************************************
 *                           P R I V A T E   D A T A
 *******************************************************************************
 */

/*******************************************************************************
 *                                 M A C R O S
 *******************************************************************************
 */

/*******************************************************************************
 *                   F U N C T I O N   D E C L A R A T I O N S
 *******************************************************************************
 */
static void __cnmTimerStopTimer(struct ADAPTER *prAdapter,
		struct TIMER *prCnmTimer, u_int8_t fgAcquireSpinlock);
static u_int8_t __cnmTimerIsTimerValid(struct ADAPTER *prAdapter,
		struct TIMER *prUserTimer);

/*******************************************************************************
 *                              F U N C T I O N S
 *******************************************************************************
 */

/*----------------------------------------------------------------------------*/
/*!
 * \brief This routine dump timer list for debug purpose
 *
 * \param[in]
 *
 * \retval
 *
 */
/*----------------------------------------------------------------------------*/
static void cnmTimerDumpTimer(struct ADAPTER *prAdapter)
{
#ifdef DUMP_TIMER
	struct ROOT_TIMER *prRootTimer;
	struct LINK_ENTRY *prLinkEntry;
	struct TIMER *prCnmTimer;
	struct LINK *prTimerList;
	int loopCnt = 0;

	prRootTimer = &prAdapter->rRootTimer;
	prTimerList = &prRootTimer->rLinkHead;

	log_dbg(CNM, INFO, "Current time:%u\n", kalGetTimeTick());

	LINK_FOR_EACH(prLinkEntry, prTimerList) {
		loopCnt++;
		if (loopCnt > prTimerList->u4NumElem) {
			log_dbg(CNM, WARN,
				"loopCnt=%d>[%d]\n",
				loopCnt, prTimerList->u4NumElem);
			break;
		}

		prCnmTimer = LINK_ENTRY(prLinkEntry, struct TIMER, rLinkEntry);

		log_dbg(CNM, INFO, "timer:%p, func:%s, ExpiredSysTime:%u\n",
			prCnmTimer,
			prCnmTimer->pFuncString,
			prCnmTimer->rExpiredSysTime);
	}
#endif
}

/*----------------------------------------------------------------------------*/
/*!
 * \brief This is an internal routine called to check if a timer exists in
 *	  timer list.
 *
 * \param[in] prCnmTimer The timer to check owned by CMN
 *
 * \retval TRUE Valid timer
 *         FALSE Invalid timer
 *
 */
/*----------------------------------------------------------------------------*/
static u_int8_t __cnmTimerIsTimerValid(struct ADAPTER *prAdapter,
		struct TIMER *prUserTimer)
{
	struct LINK *prTimerList;
	struct LINK_ENTRY *prLinkEntry;
	struct TIMER *prPendingTimer;
	struct TIMER *prCnmTimer;

	ASSERT(prAdapter);

	prCnmTimer = prUserTimer->prCnmTimer;
	if (!prCnmTimer)
		return FALSE;

	/* Check if the timer is in timer list */
	prTimerList = &(prAdapter->rRootTimer.rLinkHead);

	LINK_FOR_EACH(prLinkEntry, prTimerList) {
		prPendingTimer = LINK_ENTRY(prLinkEntry, struct TIMER,
					    rLinkEntry);

		if (prPendingTimer == prCnmTimer)
			return TRUE;
	}

	log_dbg(CNM, WARN, "invalid pending timer %p func %s\n",
			prUserTimer, prUserTimer->pFuncString);
	return FALSE;
}

/*----------------------------------------------------------------------------*/
/*!
 * \brief This routine is called to set the time to do the time out check.
 *
 * \param[in] rTimeout Time out interval from current time.
 *
 * \retval TRUE Success.
 *
 */
/*----------------------------------------------------------------------------*/
static u_int8_t cnmTimerSetTimer(struct ADAPTER *prAdapter,
				OS_SYSTIME rTimeout,
				enum ENUM_TIMER_WAKELOCK_TYPE_T eType)
{
	struct ROOT_TIMER *prRootTimer;
	u_int8_t fgNeedWakeLock;

	ASSERT(prAdapter);

	/* CNM timeout is 20s, we use 19s as threshold */
	if ((uint32_t)(rTimeout) > (uint32_t)(19 * MSEC_PER_SEC))
		DBGLOG_LIMITED(CNM, INFO, "timer > 19s\n");

	prRootTimer = &prAdapter->rRootTimer;

	kalSetTimer(prAdapter->prGlueInfo, rTimeout);

	if (eType == TIMER_WAKELOCK_REQUEST ||
	    rTimeout <= SEC_TO_SYSTIME(WAKE_LOCK_MAX_TIME) &&
	    eType == TIMER_WAKELOCK_AUTO) {
		fgNeedWakeLock = TRUE;

		if (!prRootTimer->fgWakeLocked) {
			KAL_WAKE_LOCK(prAdapter, prRootTimer->rWakeLock);
			prRootTimer->fgWakeLocked = TRUE;
		}
	} else {
		fgNeedWakeLock = FALSE;
	}

	return fgNeedWakeLock;
}

/*----------------------------------------------------------------------------*/
/*!
 * \brief This routines is called to initialize a root timer.
 *
 * \param[in] prAdapter
 *
 * \return (none)
 */
/*----------------------------------------------------------------------------*/
void cnmTimerInitialize(struct ADAPTER *prAdapter)
{
	struct ROOT_TIMER *prRootTimer;
	struct LINK *prTimerList;
	struct LINK_ENTRY *prLinkEntry;
	struct TIMER *prPendingCnmTimer;

	KAL_SPIN_LOCK_DECLARATION();

	ASSERT(prAdapter);

	prRootTimer = &prAdapter->rRootTimer;

	/* Note: glue layer have configured timer */

	log_dbg(CNM, WARN, "reset timer list\n");

	KAL_ACQUIRE_SPIN_LOCK(prAdapter, SPIN_LOCK_TIMER);

	/* Remove all pending timers */
	prTimerList = &(prAdapter->rRootTimer.rLinkHead);

	LINK_FOR_EACH(prLinkEntry, prTimerList) {
		prPendingCnmTimer = LINK_ENTRY(prLinkEntry,
			struct TIMER, rLinkEntry);

		/* Remove timer to prevent collapsing timer structure */
		__cnmTimerStopTimer(prAdapter, prPendingCnmTimer, FALSE);
	}

	LINK_INITIALIZE(&prRootTimer->rLinkHead);
	KAL_RELEASE_SPIN_LOCK(prAdapter, SPIN_LOCK_TIMER);

	KAL_WAKE_LOCK_INIT(prAdapter, prRootTimer->rWakeLock, "WLAN Timer");
	prRootTimer->fgWakeLocked = FALSE;

#if CFG_SUPPORT_HRTIMER
	KAL_ACQUIRE_SPIN_LOCK(prAdapter, SPIN_LOCK_HRTIMER_LIST);
	LINK_INITIALIZE(&prAdapter->rHrtimerList);
	KAL_RELEASE_SPIN_LOCK(prAdapter, SPIN_LOCK_HRTIMER_LIST);

	KAL_ACQUIRE_SPIN_LOCK(prAdapter, SPIN_LOCK_HRTIMER_TIMEOUT);
	LINK_INITIALIZE(&prAdapter->rTimeoutedHrtimerList);
	KAL_RELEASE_SPIN_LOCK(prAdapter, SPIN_LOCK_HRTIMER_TIMEOUT);
#endif
#if CFG_SUPPORT_ALARMTIMER
	KAL_ACQUIRE_SPIN_LOCK(prAdapter, SPIN_LOCK_ALARMTIMER_LIST);
	LINK_INITIALIZE(&prAdapter->rAlarmTimerList);
	KAL_RELEASE_SPIN_LOCK(prAdapter, SPIN_LOCK_ALARMTIMER_LIST);

	KAL_ACQUIRE_SPIN_LOCK(prAdapter, SPIN_LOCK_ALARMTIMER_TIMEOUT);
	LINK_INITIALIZE(&prAdapter->rTimeoutedAlarmTimerList);
	KAL_RELEASE_SPIN_LOCK(prAdapter, SPIN_LOCK_ALARMTIMER_TIMEOUT);
#endif
}

/*----------------------------------------------------------------------------*/
/*!
 * \brief This routines is called to destroy a root timer.
 *        When WIFI is off, the token shall be returned back to system.
 *
 * \param[in]
 *
 * \return (none)
 */
/*----------------------------------------------------------------------------*/
void cnmTimerDestroy(struct ADAPTER *prAdapter)
{
	struct ROOT_TIMER *prRootTimer;
	struct LINK *prTimerList;
	struct LINK_ENTRY *prLinkEntry;
	struct LINK_ENTRY *prLinkNextEntry;
	struct TIMER *prCnmTimer;
#if CFG_SUPPORT_HRTIMER
	struct TIMER *curr, *temp;
#endif

	KAL_SPIN_LOCK_DECLARATION();

	ASSERT(prAdapter);

	/* Legacy timer */
	prRootTimer = &prAdapter->rRootTimer;

	if (prRootTimer->fgWakeLocked) {
		KAL_WAKE_UNLOCK(prAdapter, prRootTimer->rWakeLock);
		prRootTimer->fgWakeLocked = FALSE;
	}
	KAL_WAKE_LOCK_DESTROY(prAdapter, prRootTimer->rWakeLock);

	KAL_ACQUIRE_SPIN_LOCK(prAdapter, SPIN_LOCK_TIMER);

	prTimerList = &prRootTimer->rLinkHead;
	DBGLOG(CNM, INFO, "Remaining %u timer entries", prTimerList->u4NumElem);

	if (!LINK_IS_EMPTY(prTimerList)) {
		LINK_FOR_EACH_SAFE(prLinkEntry, prLinkNextEntry, prTimerList) {
			LINK_REMOVE_KNOWN_ENTRY(prTimerList, prLinkEntry);
			prCnmTimer = LINK_ENTRY(prLinkEntry,
						struct TIMER, rLinkEntry);

			DBGLOG(CNM, INFO, "Free timer with handler %s",
			       prCnmTimer->pFuncString);
			kal_kfree(prCnmTimer);
		}
	}

	prAdapter->ucTimerDestroyCount++;
	KAL_RELEASE_SPIN_LOCK(prAdapter, SPIN_LOCK_TIMER);

#if CFG_SUPPORT_HRTIMER
	/* Hrtimer */
	KAL_ACQUIRE_SPIN_LOCK(prAdapter, SPIN_LOCK_HRTIMER_LIST);
	LINK_FOR_EACH_ENTRY_SAFE(curr, temp, &prAdapter->rHrtimerList,
				 rLinkEntry, struct TIMER) {
		kalHrtimerCancel(&curr->rHrtimer);
		LINK_REMOVE_KNOWN_ENTRY(&prAdapter->rHrtimerList,
					&curr->rLinkEntry);
	}
	KAL_RELEASE_SPIN_LOCK(prAdapter, SPIN_LOCK_HRTIMER_LIST);

	KAL_ACQUIRE_SPIN_LOCK(prAdapter, SPIN_LOCK_HRTIMER_TIMEOUT);
	LINK_FOR_EACH_ENTRY_SAFE(curr, temp, &prAdapter->rTimeoutedHrtimerList,
				 rLinkEntry, struct TIMER) {
		LINK_REMOVE_KNOWN_ENTRY(&prAdapter->rTimeoutedHrtimerList,
					&curr->rLinkEntry);
	}
	KAL_RELEASE_SPIN_LOCK(prAdapter, SPIN_LOCK_HRTIMER_TIMEOUT);
#endif
#if CFG_SUPPORT_ALARMTIMER
	/* AlarmTimer */
	KAL_ACQUIRE_SPIN_LOCK(prAdapter, SPIN_LOCK_ALARMTIMER_LIST);
	LINK_FOR_EACH_ENTRY_SAFE(curr, temp, &prAdapter->rAlarmTimerList,
				 rLinkEntry, struct TIMER) {
		kalAlarmTimerCancel(&curr->rAlarmTimer);
		LINK_REMOVE_KNOWN_ENTRY(&prAdapter->rAlarmTimerList,
					&curr->rLinkEntry);
	}
	KAL_RELEASE_SPIN_LOCK(prAdapter, SPIN_LOCK_ALARMTIMER_LIST);

	KAL_ACQUIRE_SPIN_LOCK(prAdapter, SPIN_LOCK_ALARMTIMER_TIMEOUT);
	LINK_FOR_EACH_ENTRY_SAFE(curr, temp,
				 &prAdapter->rTimeoutedAlarmTimerList,
				 rLinkEntry, struct TIMER) {
		LINK_REMOVE_KNOWN_ENTRY(&prAdapter->rTimeoutedAlarmTimerList,
					&curr->rLinkEntry);
	}
	KAL_RELEASE_SPIN_LOCK(prAdapter, SPIN_LOCK_ALARMTIMER_TIMEOUT);
#endif
	/* Note: glue layer will be responsible for timer destruction */
}

/*----------------------------------------------------------------------------*/
/*!
 * \brief This routines is called to initialize a timer.
 *
 * \param[in] prUserTimer Pointer to a timer structure owned by user.
 * \param[in] pfnFunc Pointer to the call back function.
 * \param[in] u4Data Parameter for call back function.
 *
 * \return (none)
 */
/*----------------------------------------------------------------------------*/
void
cnmTimerInitTimerOption(struct ADAPTER *prAdapter,
			struct TIMER *prUserTimer,
			PFN_MGMT_TIMEOUT_FUNC pfFunc,
			uintptr_t ulDataPtr,
			enum ENUM_TIMER_WAKELOCK_TYPE_T eType,
			const char *pFuncString)
{
	struct LINK *prTimerList;
	struct LINK_ENTRY *prLinkEntry;
	struct TIMER *prPendingTimer;
	int loopCnt = 0;

	KAL_SPIN_LOCK_DECLARATION();
	ASSERT(prAdapter);

	ASSERT(prUserTimer);

	ASSERT((eType >= TIMER_WAKELOCK_AUTO) && (eType < TIMER_WAKELOCK_NUM));

	KAL_ACQUIRE_SPIN_LOCK(prAdapter, SPIN_LOCK_TIMER);

	/* Remove pending timer */
	prTimerList = &(prAdapter->rRootTimer.rLinkHead);

	LINK_FOR_EACH(prLinkEntry, prTimerList) {
		loopCnt++;
		if (loopCnt > prTimerList->u4NumElem) {
			log_dbg(CNM, WARN,
				"loopCnt=%d>[%d]\n",
				loopCnt, prTimerList->u4NumElem);
			cnmTimerDumpTimer(prAdapter);
			break;
		}

		prPendingTimer = LINK_ENTRY(prLinkEntry,
			struct TIMER, rLinkEntry);

		if (prPendingTimer &&
		    prPendingTimer == prUserTimer->prCnmTimer) {
			log_dbg(CNM, WARN, "re-init timer, timer %p func %s\n",
				prUserTimer, pFuncString);

			/* Remove pending timer to prevent
			 * collapsing timer list.
			 */
			__cnmTimerStopTimer(prAdapter,
					    prUserTimer->prCnmTimer,
					    FALSE);
			break;
		}
	}

	LINK_ENTRY_INITIALIZE(&prUserTimer->rLinkEntry);

	prUserTimer->pfMgmtTimeOutFunc = pfFunc;
	prUserTimer->ulDataPtr = ulDataPtr;
	prUserTimer->eType = eType;

	prUserTimer->prUserTimer = NULL;
	prUserTimer->prCnmTimer  = NULL;
	prUserTimer->prAdapter = prAdapter;
	DBGLOG(CNM, LOUD,
	       "Init timer, type=%u, U.timer %p, func %s\n",
	       prUserTimer->eTimerType,
	       prUserTimer, prUserTimer->pFuncString);

	prUserTimer->pFuncString = pFuncString;

	KAL_RELEASE_SPIN_LOCK(prAdapter, SPIN_LOCK_TIMER);
}

#if CFG_SUPPORT_HRTIMER
void
cnmTimerInitHrtimerImpl(struct ADAPTER *prAdapter,
			struct TIMER *prTimer,
			PFN_MGMT_TIMEOUT_FUNC pfFunc,
			uintptr_t ulDataPtr)
{
	KAL_SPIN_LOCK_DECLARATION();

	kalHrtimerInit(&prTimer->rHrtimer);
	prTimer->pfHrtimeoutFunc = pfFunc;
	prTimer->prHrFuncPara = ulDataPtr;
	prTimer->prHrAdapter = prAdapter;

	KAL_ACQUIRE_SPIN_LOCK(prAdapter, SPIN_LOCK_HRTIMER_LIST);
	LINK_ENTRY_INITIALIZE(&prTimer->rLinkEntry);
	KAL_RELEASE_SPIN_LOCK(prAdapter, SPIN_LOCK_HRTIMER_LIST);

	KAL_ACQUIRE_SPIN_LOCK(prAdapter, SPIN_LOCK_HRTIMER_TIMEOUT);
	LINK_ENTRY_INITIALIZE(&prTimer->rHrtimeoutLinkEntry);
	KAL_RELEASE_SPIN_LOCK(prAdapter, SPIN_LOCK_HRTIMER_TIMEOUT);
}
#endif

#if CFG_SUPPORT_ALARMTIMER
void
cnmTimerInitAlarmTimerImpl(struct ADAPTER *prAdapter,
			struct TIMER *prTimer,
			PFN_MGMT_TIMEOUT_FUNC pfFunc,
			uintptr_t ulDataPtr)
{
	KAL_SPIN_LOCK_DECLARATION();

	kalAlarmTimerInit(&prTimer->rAlarmTimer);
	prTimer->pfAlarmTimeoutFunc = pfFunc;
	prTimer->prAlarmFuncPara = ulDataPtr;
	prTimer->prAlarmAdapter = prAdapter;

	KAL_ACQUIRE_SPIN_LOCK(prAdapter, SPIN_LOCK_ALARMTIMER_LIST);
	LINK_ENTRY_INITIALIZE(&prTimer->rLinkEntry);
	KAL_RELEASE_SPIN_LOCK(prAdapter, SPIN_LOCK_ALARMTIMER_LIST);

	KAL_ACQUIRE_SPIN_LOCK(prAdapter, SPIN_LOCK_ALARMTIMER_TIMEOUT);
	LINK_ENTRY_INITIALIZE(&prTimer->rAlarmTimeoutLinkEntry);
	KAL_RELEASE_SPIN_LOCK(prAdapter, SPIN_LOCK_ALARMTIMER_TIMEOUT);
}

#endif

/* prTimer could be pointer to User or CNM timer structure */
int32_t timerPendingTimer(struct TIMER *prTimer)
{
	struct TIMER *prCnmTimer;
	struct ADAPTER *prAdapter;

	if (!prTimer) {
		DBGLOG(CNM, LOUD, "Timer NULL");
		return FALSE;
	}

	switch (prTimer->eTimerType) {
#if CFG_SUPPORT_HRTIMER
	case TIMER_HRTIMER:
		return prTimer->rLinkEntry.prNext != NULL ||
			prTimer->rHrtimeoutLinkEntry.prNext != NULL;
#endif
#if CFG_SUPPORT_ALARMTIMER
	case TIMER_ALARMTIMER:
		return prTimer->rLinkEntry.prNext != NULL ||
			prTimer->rAlarmTimeoutLinkEntry.prNext != NULL;
#endif
	/* Legacy Timer List */
	default:
		prCnmTimer = prTimer->prCnmTimer;
		prAdapter = prTimer->prAdapter;

		if (!prCnmTimer) {
			DBGLOG(CNM, LOUD,
			       "CNM timer NULL for %p %s, not started?",
			       prTimer, prTimer->pFuncString);
			return FALSE;
		}

		/* User keeps prCnmTimer, with CNM go through cnmTimerDestroy */
		if (!prAdapter)
			return FALSE;

		if (prTimer->ucTimerDestroyCount !=
		    prAdapter->ucTimerDestroyCount) {
			DBGLOG(CNM, WARN,
			       "Fix timer %p %s DestroyCount from %u to %u",
			       prTimer, prTimer->pFuncString,
			       prTimer->ucTimerDestroyCount,
			       prAdapter->ucTimerDestroyCount);
			prTimer->prCnmTimer = NULL;
			prTimer->ucTimerDestroyCount =
				prAdapter->ucTimerDestroyCount;
			return FALSE;
		}

		return prCnmTimer->rLinkEntry.prNext != NULL;
	}
}

/*----------------------------------------------------------------------------*/
/*!
 * \brief This routines is called to stop a timer.
 *
 * \param[in] prTimer Pointer to a timer structure owned by User or CNM.
 *
 * \return (none)
 */
/*----------------------------------------------------------------------------*/
static void __cnmTimerStopTimer(struct ADAPTER *prAdapter,
				struct TIMER *prTimer,
				u_int8_t fgAcquireSpinlock)
{
	struct ROOT_TIMER *prRootTimer;
	struct TIMER *prCnmTimer;

	KAL_SPIN_LOCK_DECLARATION();

	ASSERT(prAdapter);
	ASSERT(prTimer);

	prRootTimer = &prAdapter->rRootTimer;

	if (fgAcquireSpinlock)
		KAL_ACQUIRE_SPIN_LOCK(prAdapter, SPIN_LOCK_TIMER);

	if (timerPendingTimer(prTimer)) {
		prCnmTimer = prTimer->prCnmTimer;

		LINK_REMOVE_KNOWN_ENTRY(&prRootTimer->rLinkHead,
					&prCnmTimer->rLinkEntry);

		prCnmTimer->prUserTimer->prCnmTimer = NULL;
		DBGLOG(CNM, LOUD, "Free c=%p, u=%p, c=%p, func=%s",
			       prCnmTimer,
			       prCnmTimer->prUserTimer,
			       prCnmTimer->prUserTimer->prCnmTimer,
			       prCnmTimer->prUserTimer->pFuncString);
		kal_kfree(prCnmTimer);

		/* Reduce dummy timeout for power saving,
		 * especially HIF activity. If two or more timers
		 * exist and being removed timer is smallest,
		 * this dummy timeout will still happen, but it is OK.
		 */
		if (LINK_IS_EMPTY(&prRootTimer->rLinkHead)) {
			kalCancelTimer(prAdapter->prGlueInfo);

			if (fgAcquireSpinlock && prRootTimer->fgWakeLocked) {
				KAL_WAKE_UNLOCK(prAdapter,
					prRootTimer->rWakeLock);
				prRootTimer->fgWakeLocked = FALSE;
			}
		}
	}

	if (fgAcquireSpinlock)
		KAL_RELEASE_SPIN_LOCK(prAdapter, SPIN_LOCK_TIMER);
}

#if CFG_SUPPORT_HRTIMER
static void cnmTimerStopHrtimer_impl(struct ADAPTER *prAdapter,
				     struct TIMER *prTimer)
{
	KAL_SPIN_LOCK_DECLARATION();

	kalHrtimerCancel(&prTimer->rHrtimer);

	KAL_ACQUIRE_SPIN_LOCK(prAdapter, SPIN_LOCK_HRTIMER_LIST);
	LINK_TRY_REMOVE_ENTRY(&prAdapter->rHrtimerList,
				&prTimer->rLinkEntry);
	KAL_RELEASE_SPIN_LOCK(prAdapter, SPIN_LOCK_HRTIMER_LIST);

	KAL_ACQUIRE_SPIN_LOCK(prAdapter, SPIN_LOCK_HRTIMER_TIMEOUT);
	LINK_TRY_REMOVE_ENTRY(&prAdapter->rTimeoutedHrtimerList,
			       &prTimer->rHrtimeoutLinkEntry);
	KAL_RELEASE_SPIN_LOCK(prAdapter, SPIN_LOCK_HRTIMER_TIMEOUT);
}
#endif
#if CFG_SUPPORT_ALARMTIMER
static void cnmTimerStopAlarmTimer_impl(struct ADAPTER *prAdapter,
				     struct TIMER *prTimer)
{
	KAL_SPIN_LOCK_DECLARATION();

	kalAlarmTimerCancel(&prTimer->rAlarmTimer);

	KAL_ACQUIRE_SPIN_LOCK(prAdapter, SPIN_LOCK_ALARMTIMER_LIST);
	LINK_TRY_REMOVE_ENTRY(
		&prAdapter->rAlarmTimerList, &prTimer->rLinkEntry);
	KAL_RELEASE_SPIN_LOCK(prAdapter, SPIN_LOCK_ALARMTIMER_LIST);

	KAL_ACQUIRE_SPIN_LOCK(prAdapter, SPIN_LOCK_ALARMTIMER_TIMEOUT);
	LINK_TRY_REMOVE_ENTRY(&prAdapter->rTimeoutedAlarmTimerList,
			       &prTimer->rAlarmTimeoutLinkEntry);
	KAL_RELEASE_SPIN_LOCK(prAdapter, SPIN_LOCK_ALARMTIMER_TIMEOUT);
}
#endif

/*----------------------------------------------------------------------------*/
/*!
 * \brief This routines is called to stop a timer.
 *
 * \param[in] prUserTimer Pointer to a timer structure owned by caller.
 *
 * \return (none)
 */
/*----------------------------------------------------------------------------*/
void cnmTimerStopTimer(struct ADAPTER *prAdapter, struct TIMER *prUserTimer)
{
	ASSERT(prAdapter);
	ASSERT(prUserTimer);

	switch (prUserTimer->eTimerType) {
#if CFG_SUPPORT_HRTIMER
	case TIMER_HRTIMER:
		cnmTimerStopHrtimer_impl(prAdapter, prUserTimer);
		break;
#endif
#if CFG_SUPPORT_ALARMTIMER
	case TIMER_ALARMTIMER:
		cnmTimerStopAlarmTimer_impl(prAdapter, prUserTimer);
		break;
#endif
	default:
		DBGLOG_LIMITED(CNM, TRACE,
			       "stop timer, type=%u U.timer %p, C.timer %p, func %s\n",
			       prUserTimer->eTimerType,
			       prUserTimer, prUserTimer->prCnmTimer,
			       prUserTimer->pFuncString);

		__cnmTimerStopTimer(prAdapter, prUserTimer, TRUE);
		break;
	}
}

/* Duplicate a CNM Timer structure from prUserTimer */
static struct TIMER *cnmDuplicateTimerStruct(struct ADAPTER *prAdapter,
					     struct TIMER *prUserTimer)
{
	struct TIMER *prCnmTimer;

	do {
		prCnmTimer = kal_kmalloc(sizeof(*prCnmTimer), GFP_ATOMIC);
	} while (!prCnmTimer);

	prUserTimer->prUserTimer = prUserTimer;
	prUserTimer->ucTimerDestroyCount = prAdapter->ucTimerDestroyCount;
	prUserTimer->prCnmTimer = prCnmTimer;
	kalMemCopy(prCnmTimer, prUserTimer, sizeof(*prCnmTimer));

	DBGLOG(CNM, LOUD, "Duplicate type=%u, %p to %p, func %s",
	       prUserTimer->eTimerType,
	       prUserTimer, prCnmTimer, prUserTimer->pFuncString);

	return prCnmTimer;
}

/*----------------------------------------------------------------------------*/
/*!
 * \brief This routines is called to start a timer with wake_lock.
 *
 * \param[in] prUserTimer Pointer to a timer structure owned by caller.
 * \param[in] u4TimeoutMs Timeout to issue the timer and call back function
 *                        (unit: ms).
 *
 * \return (none)
 */
/*----------------------------------------------------------------------------*/
void cnmTimerStartTimerList(struct ADAPTER *prAdapter,
			    struct TIMER *prUserTimer, uint32_t u4TimeoutMs)
{
	struct TIMER *prCnmTimer;
	struct ROOT_TIMER *prRootTimer;
	struct LINK *prTimerList;
	OS_SYSTIME rCurSysTime, rExpiredSysTime, rTimeoutSystime;
	OS_SYSTIME rInvalidNextExpiredSysTime;
	u_int8_t fgInvalidTime = FALSE;

	KAL_SPIN_LOCK_DECLARATION();

	ASSERT(prAdapter);
	ASSERT(prUserTimer);

	if (!prUserTimer->pfMgmtTimeOutFunc) {
		DBGLOG_LIMITED(CNM, WARN,
			       "start timer, timer %p func is NULL %d ms\n",
			       prUserTimer, u4TimeoutMs);
	} else {
		DBGLOG_LIMITED(CNM, TRACE,
			       "start timer, timer %p func %s %d ms\n",
			       prUserTimer, prUserTimer->pFuncString,
			       u4TimeoutMs);
	}

	KAL_ACQUIRE_SPIN_LOCK(prAdapter, SPIN_LOCK_TIMER);

	prRootTimer = &prAdapter->rRootTimer;
	prTimerList = &prRootTimer->rLinkHead;

	if (prAdapter->fgCnmDoTimeOut) {
		/* monitor the timer start in callback */
		DBGLOG_LIMITED(CNM, TRACE,
			"In DoTimeOut, timer %p func %s %d ms timercount %d\n",
			prUserTimer, prUserTimer->pFuncString,
			u4TimeoutMs, prTimerList->u4NumElem);
	}

	if (u4TimeoutMs > (19 * MSEC_PER_SEC))
		DBGLOG_LIMITED(CNM, INFO,
			"start timer > 19s, timer %d ms\n", u4TimeoutMs);

	/* If timeout interval is larger than 1 minute, the mod value is set
	 * to the timeout value first, then per minutue.
	 */
	if (u4TimeoutMs > MSEC_PER_MIN) {
		ASSERT(u4TimeoutMs <= ((uint32_t) 0xFFFF * MSEC_PER_MIN));

		prUserTimer->u2Minutes = (uint16_t)(u4TimeoutMs / MSEC_PER_MIN);
		u4TimeoutMs -= (prUserTimer->u2Minutes * MSEC_PER_MIN);
		if (u4TimeoutMs == 0) {
			u4TimeoutMs = MSEC_PER_MIN;
			prUserTimer->u2Minutes--;
		}
	} else {
		prUserTimer->u2Minutes = 0;
	}

	/* The assertion check if MSEC_TO_SYSTIME() may be overflow. */
	ASSERT(u4TimeoutMs < (((uint32_t) 0x80000000 - MSEC_PER_SEC) / KAL_HZ));
	rTimeoutSystime = MSEC_TO_SYSTIME(u4TimeoutMs);
	if (rTimeoutSystime == 0)
		rTimeoutSystime = 1;

	rCurSysTime = kalGetTimeTick();
	rExpiredSysTime = rCurSysTime + rTimeoutSystime;

	/* Check if root timer expired but not timeout. */
	if (TIME_BEFORE(prRootTimer->rNextExpiredSysTime, rCurSysTime) &&
	    !KAL_TEST_BIT(GLUE_FLAG_TIMEOUT_BIT,
			  prAdapter->prGlueInfo->ulFlag)) {
		fgInvalidTime = TRUE;
		rInvalidNextExpiredSysTime = prRootTimer->rNextExpiredSysTime;
		KAL_SET_BIT(GLUE_FLAG_TIMEOUT_BIT,
				       prAdapter->prGlueInfo->ulFlag);
	}

	/* If no timer pending or the fast time interval is used. */
	if (LINK_IS_EMPTY(prTimerList) ||
	    TIME_BEFORE(rExpiredSysTime, prRootTimer->rNextExpiredSysTime)) {
		prRootTimer->rNextExpiredSysTime = rExpiredSysTime;
		cnmTimerSetTimer(prAdapter, rTimeoutSystime,
				 prUserTimer->eType);
	}

	/* Add this timer to checking list */
	prUserTimer->rExpiredSysTime = rExpiredSysTime;

	if (!timerPendingTimer(prUserTimer)) {
		prCnmTimer = cnmDuplicateTimerStruct(prAdapter, prUserTimer);
		if (prCnmTimer)
			LINK_INSERT_TAIL(prTimerList, &prCnmTimer->rLinkEntry);
	} else {
		/* already in the lined-list, update the values accordingly */
		prCnmTimer = prUserTimer->prCnmTimer;

		DBGLOG(CNM, INFO,
		       "Update CNM timer values, rExpiredSysTime: %u->%u, u2Minutes: %u->%u",
		       prCnmTimer->rExpiredSysTime, rExpiredSysTime,
		       prCnmTimer->u2Minutes, prUserTimer->u2Minutes);

		prCnmTimer->rExpiredSysTime = prUserTimer->rExpiredSysTime;
		prCnmTimer->u2Minutes = prUserTimer->u2Minutes;
	}

	KAL_RELEASE_SPIN_LOCK(prAdapter, SPIN_LOCK_TIMER);

	if (fgInvalidTime) {
		DBGLOG_LIMITED(CNM, WARN,
			"Invalid NextExpiredSysTime: %u, currentSysTime: %u\n",
			rInvalidNextExpiredSysTime, rCurSysTime);
	}
}

#if CFG_SUPPORT_HRTIMER
void cnmTimerStartHrtimer(struct ADAPTER *prAdapter, struct TIMER *prTimer,
	uint32_t u4TimeoutMs)
{
	KAL_SPIN_LOCK_DECLARATION();

	cnmTimerStopHrtimer_impl(prAdapter, prTimer);
	kalHrtimerStart(&prTimer->rHrtimer, u4TimeoutMs);

	KAL_ACQUIRE_SPIN_LOCK(prAdapter, SPIN_LOCK_HRTIMER_LIST);
	LINK_INSERT_TAIL(&prAdapter->rHrtimerList, &prTimer->rLinkEntry);
	KAL_RELEASE_SPIN_LOCK(prAdapter, SPIN_LOCK_HRTIMER_LIST);
}
#endif

#if CFG_SUPPORT_ALARMTIMER
void cnmTimerStartAlarmTimer(struct ADAPTER *prAdapter, struct TIMER *prTimer,
	uint32_t u4TimeoutMs)
{
	KAL_SPIN_LOCK_DECLARATION();

	cnmTimerStopAlarmTimer_impl(prAdapter, prTimer);
	kalAlarmTimerStart(&prTimer->rAlarmTimer, u4TimeoutMs);

	KAL_ACQUIRE_SPIN_LOCK(prAdapter, SPIN_LOCK_ALARMTIMER_LIST);
	LINK_INSERT_TAIL(&prAdapter->rAlarmTimerList, &prTimer->rLinkEntry);
	KAL_RELEASE_SPIN_LOCK(prAdapter, SPIN_LOCK_ALARMTIMER_LIST);
}
#endif

void cnmTimerStartTimer(struct ADAPTER *prAdapter, struct TIMER *prTimer,
	uint32_t u4TimeoutMs)
{
	switch (prTimer->eTimerType) {
#if CFG_SUPPORT_HRTIMER
	case TIMER_HRTIMER:
		if (u4TimeoutMs == 0)
			u4TimeoutMs = 1;
		cnmTimerStartHrtimer(prAdapter, prTimer, u4TimeoutMs);
		break;
#endif
#if CFG_SUPPORT_ALARMTIMER
	case TIMER_ALARMTIMER:
		if (u4TimeoutMs == 0)
			u4TimeoutMs = 1;
		cnmTimerStartAlarmTimer(prAdapter, prTimer, u4TimeoutMs);
		break;

#endif
	default:
		cnmTimerStartTimerList(prAdapter, prTimer, u4TimeoutMs);
		break;
	}
}

/*----------------------------------------------------------------------------*/
/*!
 * \brief This routines is called to check the timer list.
 *
 * \param[in]
 *
 * \return (none)
 */
/*----------------------------------------------------------------------------*/
void cnmTimerDoTimeOutCheck(struct ADAPTER *prAdapter)
{
	struct ROOT_TIMER *prRootTimer;
	struct LINK *prTimerList;
	struct LINK_ENTRY *prLinkEntry;
	struct TIMER *prCnmTimer;
	OS_SYSTIME rCurSysTime;
	PFN_MGMT_TIMEOUT_FUNC pfMgmtTimeOutFunc;
	uintptr_t ulTimeoutDataPtr;
	u_int8_t fgNeedWakeLock;
	enum ENUM_TIMER_WAKELOCK_TYPE_T eType = TIMER_WAKELOCK_NONE;
	int loopCnt = 0;

	KAL_SPIN_LOCK_DECLARATION();

	ASSERT(prAdapter);

	/* acquire spin lock */
	KAL_ACQUIRE_SPIN_LOCK(prAdapter, SPIN_LOCK_TIMER);

	prRootTimer = &prAdapter->rRootTimer;
	prTimerList = &prRootTimer->rLinkHead;

	rCurSysTime = kalGetTimeTick();

	/* Set the permitted max timeout value for new one */
	prRootTimer->rNextExpiredSysTime
		= rCurSysTime + MGMT_MAX_TIMEOUT_INTERVAL;

	log_dbg(CNM, TRACE, "loop start [%d]\n", prTimerList->u4NumElem);
	prAdapter->fgCnmDoTimeOut = TRUE;

	LINK_FOR_EACH(prLinkEntry, prTimerList) {
		loopCnt++;
		if (loopCnt > prTimerList->u4NumElem) {
			log_dbg(CNM, WARN,
				"loopCnt=%d>[%d]\n",
				loopCnt, prTimerList->u4NumElem);
			cnmTimerDumpTimer(prAdapter);
			break;
		}

		prCnmTimer = LINK_ENTRY(prLinkEntry, struct TIMER, rLinkEntry);
		ASSERT(prCnmTimer);

		/* Check if this entry is timeout. */
		if (!TIME_BEFORE(rCurSysTime, prCnmTimer->rExpiredSysTime)) {
			/* rCurSysTime >= rExpiredSysTime */
			if (timerPendingTimer(prCnmTimer)) {
				struct TIMER *prUserTimer;

				prUserTimer = prCnmTimer->prUserTimer;
				pfMgmtTimeOutFunc =
					prCnmTimer->pfMgmtTimeOutFunc;
				ulTimeoutDataPtr = prCnmTimer->ulDataPtr;

				__cnmTimerStopTimer(prAdapter, prCnmTimer,
						    FALSE);

				if (prUserTimer->u2Minutes > 0) {
					/* get a new node to insert */
					prCnmTimer = cnmDuplicateTimerStruct(
							prAdapter, prUserTimer);

					prUserTimer->u2Minutes--;
					prUserTimer->rExpiredSysTime =
						rCurSysTime +
						MSEC_TO_SYSTIME(MSEC_PER_MIN) -
						(rCurSysTime -
						prUserTimer->rExpiredSysTime);

					prCnmTimer->u2Minutes =
						prUserTimer->u2Minutes;
					prCnmTimer->rExpiredSysTime =
						prUserTimer->rExpiredSysTime;
					LINK_INSERT_TAIL(prTimerList,
						&prCnmTimer->rLinkEntry);
				} else if (pfMgmtTimeOutFunc) {
					KAL_RELEASE_SPIN_LOCK(prAdapter,
						SPIN_LOCK_TIMER);

					DBGLOG(CNM, TRACE,
						"timer timeout, timer U:%p func %s\n",
						prUserTimer,
						prUserTimer->pFuncString);

					pfMgmtTimeOutFunc(prAdapter,
							  ulTimeoutDataPtr);
					KAL_ACQUIRE_SPIN_LOCK(prAdapter,
						SPIN_LOCK_TIMER);
				}
			} else {
				log_dbg(CNM, WARN,
					"A TIMER %p func %s in the list, but timerPendingTimer()=False",
					prCnmTimer, prCnmTimer->pFuncString);
				cnmTimerDumpTimer(prAdapter);
			}

			/* Search entire list again because of nest del and add
			 * timers and current MGMT_TIMER could be volatile after
			 * stopped
			 */
			prLinkEntry = (struct LINK_ENTRY *) prTimerList;
			if (prLinkEntry == NULL)
				break;
			loopCnt = 0;

			prRootTimer->rNextExpiredSysTime
				= rCurSysTime + MGMT_MAX_TIMEOUT_INTERVAL;
		} else if (TIME_BEFORE(prCnmTimer->rExpiredSysTime,
			prRootTimer->rNextExpiredSysTime)) {
			prRootTimer->rNextExpiredSysTime =
				prCnmTimer->rExpiredSysTime;

			if (prCnmTimer->eType == TIMER_WAKELOCK_REQUEST)
				eType = TIMER_WAKELOCK_REQUEST;
			else if (eType != TIMER_WAKELOCK_REQUEST &&
				 prCnmTimer->eType == TIMER_WAKELOCK_AUTO)
				eType = TIMER_WAKELOCK_AUTO;
		}
	}	/* end of for loop */

	DBGLOG(CNM, TRACE, "loop end\n");
	prAdapter->fgCnmDoTimeOut = FALSE;

	/* Setup the prNext timeout event. It is possible the timer was already
	 * set in the above timeout callback function.
	 */
	fgNeedWakeLock = FALSE;
	if (!LINK_IS_EMPTY(prTimerList)) {
		ASSERT(TIME_AFTER(
			prRootTimer->rNextExpiredSysTime, rCurSysTime));

		fgNeedWakeLock = cnmTimerSetTimer(prAdapter,
			(OS_SYSTIME)((int32_t) prRootTimer->rNextExpiredSysTime
				- (int32_t) rCurSysTime),
			eType);
	}

	if (prRootTimer->fgWakeLocked && !fgNeedWakeLock) {
		KAL_WAKE_UNLOCK(prAdapter, prRootTimer->rWakeLock);
		prRootTimer->fgWakeLocked = FALSE;
	}

	/* release spin lock */
	KAL_RELEASE_SPIN_LOCK(prAdapter, SPIN_LOCK_TIMER);
}

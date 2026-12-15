/*
 * Steam Deck: the controller drives the launcher's mouse pointer (see pad_cursor.h).
 * SDL3 is the AppImage's own copy (usr/lib), loaded with dlopen so the launcher links
 * nothing new; only the few gamepad calls below are used, and SDL never opens a window.
 */
#include "pad_cursor.h"
#include "ui_common.h"

#include <cmath>
#include <dlfcn.h>
#include <functional>
#include <QAbstractScrollArea>
#include <QApplication>
#include <QCheckBox>
#include <QScrollArea>
#include <QScrollBar>
#include <QCoreApplication>
#include <QCursor>
#include <QElapsedTimer>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPointer>
#include <QScreen>
#include <QTimer>
#include <QWheelEvent>
#include <QWidget>

using namespace Ui;

namespace {

/* SDL3's ABI: the values and signatures of SDL3/SDL_init.h and SDL3/SDL_gamepad.h */
typedef unsigned int SdlId;
enum : unsigned { kSdlInitGamepad = 0x00002000u };
enum { kAxisLeftX = 0, kAxisLeftY = 1, kAxisRightX = 2, kAxisRightY = 3 };
enum { kBtnSouth = 0, kBtnEast = 1, kBtnLeftStick = 7, kBtnRightStick = 8, kBtnDpadUp = 11, kBtnDpadDown = 12 };

struct Sdl {
	void *lib = nullptr;
	bool ( *Init )( unsigned ) = nullptr;
	void ( *Quit )( void ) = nullptr;
	SdlId *( *GetGamepads )( int * ) = nullptr;
	void *( *OpenGamepad )( SdlId ) = nullptr;
	void ( *CloseGamepad )( void * ) = nullptr;
	bool ( *GamepadConnected )( void * ) = nullptr;
	void ( *UpdateGamepads )( void ) = nullptr;
	short ( *GetGamepadAxis )( void *, int ) = nullptr;
	bool ( *GetGamepadButton )( void *, int ) = nullptr;
	void ( *SetGamepadEventsEnabled )( bool ) = nullptr;
	void ( *SetJoystickEventsEnabled )( bool ) = nullptr;
	void ( *Free )( void * ) = nullptr;
	/* VOYAGERSP_TEST_PAD only: a virtual gamepad to drive */
	SdlId ( *AttachVirtualJoystick )( const void * ) = nullptr;
	void *( *OpenJoystick )( SdlId ) = nullptr;
	bool ( *SetJoystickVirtualAxis )( void *, int, short ) = nullptr;
	bool ( *SetJoystickVirtualButton )( void *, int, bool ) = nullptr;
};

Sdl g_sdl;
bool g_up = false;			/* SDL_Init done */
void *g_pad = nullptr;		/* the open SDL_Gamepad */
QPointer<QTimer> g_timer;

bool loadSdl()
{
	const QByteArray own = ( QCoreApplication::applicationDirPath() + "/../lib/libSDL3.so.0" ).toLocal8Bit();
	g_sdl.lib = dlopen( own.constData(), RTLD_NOW | RTLD_LOCAL );
	if ( !g_sdl.lib )
		g_sdl.lib = dlopen( "libSDL3.so.0", RTLD_NOW | RTLD_LOCAL );
	if ( !g_sdl.lib )
		return false;
#define SYM( field, name ) g_sdl.field = reinterpret_cast<decltype( g_sdl.field )>( dlsym( g_sdl.lib, name ) ); if ( !g_sdl.field ) return false
	SYM( Init, "SDL_Init" );
	SYM( Quit, "SDL_Quit" );
	SYM( GetGamepads, "SDL_GetGamepads" );
	SYM( OpenGamepad, "SDL_OpenGamepad" );
	SYM( CloseGamepad, "SDL_CloseGamepad" );
	SYM( GamepadConnected, "SDL_GamepadConnected" );
	SYM( UpdateGamepads, "SDL_UpdateGamepads" );
	SYM( GetGamepadAxis, "SDL_GetGamepadAxis" );
	SYM( GetGamepadButton, "SDL_GetGamepadButton" );
	SYM( SetGamepadEventsEnabled, "SDL_SetGamepadEventsEnabled" );
	SYM( SetJoystickEventsEnabled, "SDL_SetJoystickEventsEnabled" );
	SYM( Free, "SDL_free" );
	SYM( AttachVirtualJoystick, "SDL_AttachVirtualJoystick" );
	SYM( OpenJoystick, "SDL_OpenJoystick" );
	SYM( SetJoystickVirtualAxis, "SDL_SetJoystickVirtualAxis" );
	SYM( SetJoystickVirtualButton, "SDL_SetJoystickVirtualButton" );
#undef SYM
	return true;
}

/* the window a key or click should go to: an open popup or dialog first */
QWidget *keyTarget()
{
	QWidget *t = QApplication::activePopupWidget();
	if ( !t ) t = QApplication::activeModalWidget();
	if ( !t ) t = QApplication::focusWidget();
	if ( !t ) t = QApplication::activeWindow();
	return t;
}

void sendMouse( QWidget *w, QEvent::Type type, const QPoint &global, Qt::MouseButtons held )
{
	if ( !w )
		return;
	const Qt::MouseButton b = type == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton;
	QMouseEvent ev( type, QPointF( w->mapFromGlobal( global ) ), QPointF( global ), b, held, Qt::NoModifier );
	QApplication::sendEvent( w, &ev );
}

class Poller : public QObject {
public:
	explicit Poller( QObject *parent ) : QObject( parent ) {}

	void tick()
	{
		if ( !g_pad || !g_sdl.GamepadConnected( g_pad ) ) {
			if ( g_pad ) {
				g_sdl.CloseGamepad( g_pad );
				g_pad = nullptr;
			}
			if ( ++m_scan % 60 == 1 )	/* look for a gamepad about once a second */
				openFirst();
			if ( !g_pad )
				return;
		}
		g_sdl.UpdateGamepads();
		qint64 ms = 16;
		if ( m_clock.isValid() )
			ms = m_clock.restart();
		else
			m_clock.start();
		const double dt = double( qBound( qint64( 1 ), ms, qint64( 50 ) ) ) / 1000.0;

		/* either stick moves the pointer: full tilt crosses most of the screen in a second,
		   squared tilt for fine control near the centre */
		double vx = 0, vy = 0;
		const int axes[2][2] = { { kAxisLeftX, kAxisLeftY }, { kAxisRightX, kAxisRightY } };
		for ( const auto &a : axes ) {
			const double x = g_sdl.GetGamepadAxis( g_pad, a[0] ) / 32767.0;
			const double y = g_sdl.GetGamepadAxis( g_pad, a[1] ) / 32767.0;
			const double m = std::sqrt( x * x + y * y );
			const double dead = 0.15;
			if ( m <= dead )
				continue;
			double f = qMin( 1.0, ( m - dead ) / ( 1.0 - dead ) );
			f *= f;
			vx += x / m * f;
			vy += y / m * f;
		}
		if ( vx != 0 || vy != 0 ) {
			const QScreen *s = QGuiApplication::screenAt( QCursor::pos() );
			const double speed = ( s ? s->geometry().width() : 1280 ) * 0.8;
			m_accX += vx * speed * dt;
			m_accY += vy * speed * dt;
			const int dx = int( m_accX ), dy = int( m_accY );
			if ( dx || dy ) {
				m_accX -= dx;
				m_accY -= dy;
				const QPoint p = QCursor::pos() + QPoint( dx, dy );
				QCursor::setPos( p );
				if ( m_held )
					sendMouse( m_held, QEvent::MouseMove, p, Qt::LeftButton );
			}
		} else {
			m_accX = m_accY = 0;
		}

		/* A or a stick / trackpad press clicks (held, it drags a slider) */
		const bool click = g_sdl.GetGamepadButton( g_pad, kBtnSouth ) || g_sdl.GetGamepadButton( g_pad, kBtnLeftStick )
			|| g_sdl.GetGamepadButton( g_pad, kBtnRightStick );
		if ( click && !m_click ) {
			const QPoint p = QCursor::pos();
			m_held = QApplication::widgetAt( p );
			sendMouse( m_held, QEvent::MouseButtonPress, p, Qt::LeftButton );
		} else if ( !click && m_click ) {
			sendMouse( m_held, QEvent::MouseButtonRelease, QCursor::pos(), Qt::NoButton );
			m_held = nullptr;
		}
		m_click = click;

		/* B: Escape (closes a dialog or popup) */
		const bool back = g_sdl.GetGamepadButton( g_pad, kBtnEast );
		if ( back && !m_back ) {
			if ( QWidget *t = keyTarget() ) {
				QKeyEvent down( QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier );
				QKeyEvent up( QEvent::KeyRelease, Qt::Key_Escape, Qt::NoModifier );
				QApplication::sendEvent( t, &down );
				if ( QWidget *u = keyTarget() )
					QApplication::sendEvent( u, &up );
			}
		}
		m_back = back;

		/* D-pad up/down scrolls what's under the pointer, repeating while held */
		const int dir = g_sdl.GetGamepadButton( g_pad, kBtnDpadUp ) ? 1 : g_sdl.GetGamepadButton( g_pad, kBtnDpadDown ) ? -1 : 0;
		if ( dir && ( dir != m_scrollDir || m_scrollWait <= 0 ) ) {
			/* Qt doesn't pass a synthesized wheel up to the parents, so scroll the page (or
			   list) under the pointer directly; a wheel only for anything else */
			const QPoint p = QCursor::pos();
			QWidget *w = QApplication::widgetAt( p );
			QAbstractScrollArea *area = nullptr;
			for ( QWidget *a = w; a && !area; a = a->parentWidget() )
				if ( QAbstractScrollArea *sa = qobject_cast<QAbstractScrollArea *>( a ) )
					if ( sa->verticalScrollBar() && sa->verticalScrollBar()->maximum() > 0 )
						area = sa;
			if ( area ) {
				QScrollBar *sb = area->verticalScrollBar();
				sb->setValue( sb->value() - dir * qMax( sb->singleStep() * 3, area->viewport()->height() / 6 ) );
			} else if ( w ) {
				QWheelEvent ev( QPointF( w->mapFromGlobal( p ) ), QPointF( p ), QPoint(), QPoint( 0, 120 * dir ),
					Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false );
				QApplication::sendEvent( w, &ev );
			}
			m_scrollWait = dir != m_scrollDir ? 0.35 : 0.08;
		}
		m_scrollWait -= dt;
		m_scrollDir = dir;
	}

private:
	void openFirst()
	{
		int n = 0;
		SdlId *ids = g_sdl.GetGamepads( &n );
		if ( ids && n > 0 )
			g_pad = g_sdl.OpenGamepad( ids[0] );
		if ( ids )
			g_sdl.Free( ids );
	}

	QElapsedTimer m_clock;
	unsigned m_scan = 0;
	double m_accX = 0, m_accY = 0;
	bool m_click = false, m_back = false;
	QPointer<QWidget> m_held;
	int m_scrollDir = 0;
	double m_scrollWait = 0;
};

/* VOYAGERSP_TEST_PAD: attach an SDL virtual gamepad and script it: tilt the right stick, then put
   the pointer on the auto-start box and press A, then hold the D-pad down; the log says what moved */
void testPad( QObject *ctx )
{
	struct Desc {				/* SDL_VirtualJoystickDesc (SDL 3.4, 64-bit: 136 bytes) */
		unsigned version; unsigned short type, padding, vendor, product, naxes, nbuttons, nballs, nhats,
			ntouchpads, nsensors, padding2[2]; unsigned buttonMask, axisMask; const char *name;
		const void *touchpads, *sensors; void *userdata; void *fn[8];
	} d = {};
	static_assert( sizeof( void * ) != 8 || sizeof( Desc ) == 136, "SDL_VirtualJoystickDesc" );
	d.version = sizeof d;
	d.type = 1;					/* SDL_JOYSTICK_TYPE_GAMEPAD */
	d.naxes = 6;
	d.nbuttons = 15;
	d.name = "test pad";
	void *joy = g_sdl.OpenJoystick( g_sdl.AttachVirtualJoystick( &d ) );
	log( QString( "Pad test: virtual gamepad %1" ).arg( joy ? "attached" : "failed" ) );
	if ( !joy )
		return;
	auto at = [ctx]( int ms, std::function<void()> f ) { QTimer::singleShot( ms, ctx, f ); };
	auto pos = []() { return QString( "%1,%2" ).arg( QCursor::pos().x() ).arg( QCursor::pos().y() ); };
	at( 800, [joy, pos]() { log( "Pad test: pointer at " + pos() ); g_sdl.SetJoystickVirtualAxis( joy, kAxisRightX, 32767 ); } );
	at( 1200, [joy, pos]() { g_sdl.SetJoystickVirtualAxis( joy, kAxisRightX, 0 ); log( "Pad test: after the right stick, pointer at " + pos() ); } );
	at( 1500, [joy]() {
		QCheckBox *box = nullptr;
		for ( QWidget *w : QApplication::topLevelWidgets() )
			if ( !box && w->isVisible() )
				for ( QCheckBox *c : w->findChildren<QCheckBox *>() )
					if ( c->text().contains( "automatically" ) )
						box = c;
		if ( !box ) {
			log( "Pad test: no auto-start box" );
			return;
		}
		log( QString( "Pad test: auto-start box is %1" ).arg( box->isChecked() ? "on" : "off" ) );
		box->window()->move( 0, 0 );		/* the offscreen platform may place it partly off the screen */
		for ( QWidget *a = box->parentWidget(); a; a = a->parentWidget() )
			if ( QScrollArea *sa = qobject_cast<QScrollArea *>( a ) ) {
				sa->ensureWidgetVisible( box );
				break;
			}
		QCursor::setPos( box->mapToGlobal( QPoint( 8, box->height() / 2 ) ) );
		QWidget *hit = QApplication::widgetAt( QCursor::pos() );
		log( QString( "Pad test: window %1x%2 at %3,%4, screen %5x%6" ).arg( box->window()->width() ).arg( box->window()->height() )
			.arg( box->window()->x() ).arg( box->window()->y() ).arg( box->screen()->geometry().width() ).arg( box->screen()->geometry().height() ) );
		log( QString( "Pad test: box at %1,%2, pointer %3,%4 over %5" ).arg( box->mapToGlobal( QPoint() ).x() ).arg( box->mapToGlobal( QPoint() ).y() )
			.arg( QCursor::pos().x() ).arg( QCursor::pos().y() ).arg( hit ? hit->metaObject()->className() : "nothing" ) );
		g_sdl.SetJoystickVirtualButton( joy, kBtnSouth, true );
	} );
	at( 1700, [joy]() { g_sdl.SetJoystickVirtualButton( joy, kBtnSouth, false ); } );
	at( 2200, [joy]() {
		for ( QWidget *w : QApplication::topLevelWidgets() )
			for ( QCheckBox *c : w->findChildren<QCheckBox *>() )
				if ( c->text().contains( "automatically" ) )
					log( QString( "Pad test: after A, auto-start box is %1" ).arg( c->isChecked() ? "on" : "off" ) );
		for ( QWidget *w : QApplication::topLevelWidgets() )
			for ( QScrollArea *a : w->findChildren<QScrollArea *>() ) {
				QCursor::setPos( a->viewport()->mapToGlobal( a->viewport()->rect().center() ) );
				a->verticalScrollBar()->setValue( 0 );
				QWidget *hit = QApplication::widgetAt( QCursor::pos() );
				log( QString( "Pad test: page scrolled to %1 of %2, pointer over %3" ).arg( a->verticalScrollBar()->value() )
					.arg( a->verticalScrollBar()->maximum() ).arg( hit ? hit->metaObject()->className() : "nothing" ) );
				break;
			}
		g_sdl.SetJoystickVirtualButton( joy, kBtnDpadDown, true );
	} );
	at( 2800, [joy]() {
		g_sdl.SetJoystickVirtualButton( joy, kBtnDpadDown, false );
		for ( QWidget *w : QApplication::topLevelWidgets() )
			for ( QScrollArea *a : w->findChildren<QScrollArea *>() ) {
				log( QString( "Pad test: after the D-pad, page scrolled to %1" ).arg( a->verticalScrollBar()->value() ) );
				break;
			}
		quitSoon( 200 );
	} );
}

} // namespace

void PadCursor::start( QObject *parent )
{
	if ( g_up || !loadSdl() )
		return;
	if ( !g_sdl.Init( kSdlInitGamepad ) )
		return;
	g_up = true;
	/* the state is polled; no event queue to fill up */
	g_sdl.SetGamepadEventsEnabled( false );
	g_sdl.SetJoystickEventsEnabled( false );
	Poller *p = new Poller( parent );
	g_timer = new QTimer( p );
	QObject::connect( g_timer, &QTimer::timeout, p, [p]() { p->tick(); } );
	g_timer->start( 16 );
	if ( !testEnv( "VOYAGERSP_TEST_PAD" ).isEmpty() )
		testPad( p );
}

void PadCursor::stop()
{
	if ( g_timer )
		g_timer->stop();
	if ( g_pad ) {
		g_sdl.CloseGamepad( g_pad );
		g_pad = nullptr;
	}
	if ( g_up ) {
		g_sdl.Quit();
		g_up = false;
	}
}

/* game_view_ios.h - C view of the EAGL game surface */
#pragma once
#import <UIKit/UIKit.h>

@interface GameView : UIView
- (NSInteger)surfW;
- (NSInteger)surfH;
- (void)bindGL;
- (void)swapPresent;
+ (GameView *)current;
@end

/* installed by HomeViewController before a game launch */
UIView *mcl_make_game_view(void);
